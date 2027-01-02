# A phone, tablet or folded laptop that is turned. The screen here is not a built-in one and there is no sensor, so KWin does
# not turn it by itself: that was tried with a pretend sensor (docs/TURNING.md). Here it is turned by command.
turn() { person kscreen-doctor "output.$(person kscreen-doctor -j | jq -r '[.outputs[] | select(.enabled).id][0]').rotation.$1" && wait_for 10 stands "$1"; }
stands() { # right is on its side, none is as the screen was before
  local now; now=$(person kscreen-doctor -j | jq -r '.outputs[] | select(.enabled).rotation')
  case $1 in none) is "$now" 1 ;; *) [ "$now" != 1 ] && echo "$now" | grep . ;; esac
}
# Width and height of the window "Turned", and of the whole screen.
turned_window() {
  local id
  id=$(bus --json=short call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s Turned | grep -oEm1 '[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}' | head -1)
  bus --json=short call org.kde.KWin /KWin org.kde.KWin getWindowInfo s "{$id}" | jq -r '.data[0] | "\(.width.data) \(.height.data)"'
}
turned_screen() { person kscreen-doctor -j | jq -r '.outputs[] | select(.enabled) | "\(.size.width / .scale) \(.size.height / .scale)"'; }
# It is as wide as the screen, and no higher.
fills_screen() { echo "window $(turned_window), screen $(turned_screen)" | tee /dev/stderr | awk '{ d = $2 - $5; exit !($2 > 0 && $5 > 0 && d < 2 && d > -2 && $3 + 0 <= $6 + 1) }'; }
if [ "$edition" != tv ]; then
  check "what feels how the device is held is there" test -e /usr/lib/systemd/system/iio-sensor-proxy.service
  printf '%s\n' 'import QtQuick' 'Window { title: "Turned"; visible: true; visibility: Window.Maximized; color: "#245" }' > /tmp/turned.qml
  chmod a+r /tmp/turned.qml
  as_user --unit=try-turned /usr/lib/qt6/bin/qml /tmp/turned.qml
  check "an app fills the screen" wait_for 60 fills_screen
  check "the screen turns" turn right
  check "the app turns along" wait_for 10 fills_screen
  check "it turns back" turn none
  check "the app turns back too" wait_for 10 fills_screen
  # Apps draw nothing while it is locked, and once kept their old shape afterwards: home/turned.
  echo "CHECK hands off"; sleep 3
  loginctl lock-sessions
  check "it locks before it is turned" wait_for 30 lock_is true
  sleep $((3 * slower)) # The lock screen's window comes a moment later.
  check "the screen turns while it is locked" turn right
  loginctl unlock-sessions
  check "it opens on its side" wait_for 30 lock_is false
  echo "CHECK hands on"
  check "the app fits after it was turned while locked" wait_for 20 fills_screen
  sleep $((3 * slower)); echo "CHECK shot turned"; sleep 8
  check "it stands as before" turn none
  check "and so does the app" wait_for 10 fills_screen
  systemctl --machine=crumpet@.host --user stop try-turned
fi
