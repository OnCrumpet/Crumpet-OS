# The phone in the shapes of popular phones, one after the other, while it goes on running.
# docs/PHONE-SCREENS.md says which phones these are, and how to use in_shapes in another check:
# files whose names come after this one can.

# Width and height as apps see them, and the pixels and scale that make them. KWin only makes
# screens whose width in pixels can be divided by 8, so some are a few pixels off the real ones.
shapes=(
  360x780=1080x2340@3 360x800=720x1600@2 384x832=1152x2496@3 390x844=1168x2525@2.991667
  402x874=1200x2607@2.983333 414x896=824x1784@1.991667 440x956=1320x2868@3
)
screen() {
  as_user --pipe --wait --setenv=QT_QPA_PLATFORM=wayland \
    --setenv=WAYLAND_DISPLAY="$(ls /run/user/1000 | grep -xm1 'wayland-[0-9]')" kscreen-doctor "$@"
}
# What the screen is now, written as above.
shape_now() {
  screen -j | jq -r '.outputs[] | select(.enabled) | "\(.size.width / .scale | round)x\(.size.height / .scale | round)=\(.size.width)x\(.size.height)@\(.scale)"'
}
has_shape() { is "$(shape_now | cut -d= -f1)" "$1"; }
set_shape() {
  local pixels=${1#*=} output mode; pixels=${pixels%@*}
  output=$(screen -j | jq -r '.outputs[] | select(.enabled).id')
  find_mode() { screen -j | jq -r --arg p "$pixels" '[.outputs[] | select(.enabled).modes[] | select("\(.size.width)x\(.size.height)" == $p).id][0] // empty'; }
  mode=$(find_mode)
  [ -n "$mode" ] || { screen "output.$output.addCustomMode.${pixels/x/.}.60000.full"; mode=$(find_mode); }
  screen "output.$output.mode.$mode" "output.$output.scale.${1#*@}"
  wait_for 10 has_shape "${1%=*}"
}
# Whether every window is inside the screen. An app that needs more room would lose what is outside.
# KWin also lists windows it says nothing about, such as the lock screen's.
fits() {
  local size window; size=$(shape_now | cut -d= -f1)
  [ -n "$size" ] || return 1
  for window in $(bus --json=short call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s "" | grep -oE '[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}' | sort -u); do
    bus --json=short call org.kde.KWin /KWin org.kde.KWin getWindowInfo s "{$window}"
  done | jq -rn --argjson w "${size%x*}" --argjson h "${size#*x}" '
    [inputs.data[0] | map_values(.data) | select(.width) | select(.width > $w + 1 or .height > $h + 1)]
    | if . == [] then empty else "too large for \($w)x\($h):", (.[] | "\(.width)x\(.height) \(.caption)"), halt_error(1) end' >&2
}
# in_shapes NAME [SHAPE...]: a picture of what is there now in each shape, or in those given.
in_shapes() {
  local name=$1 shape before; shift; [ $# != 0 ] || set -- "${shapes[@]}"
  # Where everything is emulated this would take an hour, and shows nothing that KVM does not.
  [ "$slower" = 1 ] || return 0
  before=$(shape_now)
  for shape in "$@"; do
    echo "CHECK key shift" # As if someone were there: our own interface goes dark after half a minute.
    check "the screen can be ${shape%=*}" set_shape "$shape"
    check "$name fits on ${shape%=*}" wait_for 10 fits
    sleep 2
    echo "CHECK shot $name-${shape%=*}"; sleep 4
  done
  check "the screen is as before" set_shape "$before"
}

no_wizard() { ! pgrep -u crumpet -af '^(/usr/bin/)?plasma-mobile-initial-start'; }
check "Plasma does not ask again what the first setup asked" no_wizard
in_shapes home
for app in market browser; do
  as_user --unit=try-$app crumpet-$app
  check "Crumpet ${app^} opens a window to try the shapes on" wait_for 90 has_window "$app"
  sleep $((12 * slower))
  in_shapes "$app"
  systemctl --machine=crumpet@.host --user stop try-$app
done
