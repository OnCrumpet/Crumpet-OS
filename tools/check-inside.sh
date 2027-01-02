#!/bin/bash
# Runs inside a started image, put there by check.py from outside. Reports on the
# port check.py added: "CHECK ok|FAIL what" for each check, "CHECK shot NAME" when there is something
# to take a picture of, "CHECK differ ONE OTHER [SHARE]" when two pictures should not show the same, in more than 0.3 of them or that share,
# "CHECK key KEY..." for keys to press, "CHECK hands off" and "CHECK hands on" around what a key
# pressed each minute would disturb, and "CHECK end" last. On a phone also "CHECK modem ..." for
# what the pretend modem should do (see modem.py), and "CHECK modem-did ..." for what it should have
# been asked. "CHECK start-code CODE" before the restart makes check.py type that one where the files are still locked. On a TV and a desk "CHECK usb ..." for the pretend USB devices (see usb/README.md). It
# runs twice, with a restart between.
edition=$1 version=$2 slower=$3
exec > /dev/virtio-ports/crumpet.check 2>&1
check() { local what=$1; shift; if "$@" > /tmp/check.out 2>&1; then echo "CHECK ok $what"; else echo "CHECK FAIL $what"; cat /tmp/check.out; fi; }
wait_for() { local end=$((SECONDS + $1 * slower)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 2; done; }
as_user() { systemd-run --machine=crumpet@.host --user --quiet --collect "$@"; }
bus() { as_user --pipe --wait busctl --user "$@"; }
is() { echo "$1"; [ "$1" = "$2" ]; }
refused() { ! touch "$1"; }
session() { loginctl list-sessions --no-legend | grep -q 'crumpet.*seat0'; }
# What each edition starts into. On a TV Plasma Bigscreen is there to be chosen.
shell=plasmashell; [ "$edition" != tv ] || shell=crumpet-home
shell_up() { pgrep -u crumpet -x $shell && pgrep -u crumpet kwin_wayland; }
bigscreen_up() { pgrep -u crumpet -x plasmashell && pgrep -u crumpet kwin_wayland; }
# KDE's shells are one program. What tells them apart is which plugins it has loaded.
own_shell() { grep -o "/usr/lib/qt6/.*" "/proc/$(pgrep -u crumpet -x plasmashell | head -1)/maps" | sort -u | tee /dev/stderr | grep -q "$1"; }
declare -A plugin=([phone]=mobileshell [desk]=taskmanager)
has_window() { bus call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s "$1" | tee /dev/stderr | grep -qi "$1"; }
# It once got stuck there, and held the start up for a minute and a half.
no_network_early() { journalctl -b --no-pager -o cat -t systemd-networkd | tee /dev/stderr | { ! grep -q .; }; }
# A screen for X11 programs, Xwayland, is something else and keeps no such log.
no_x11() { [ ! -e /var/log/Xorg.0.log ]; }
# usb plug|unplug|press|did|loose DEVICE ...: what check.py should do with a pretend USB device (usb/README.md). It is
# done, or has failed, before anything asked for later is. Not inside a "check", which keeps what is said.
usb() { echo "CHECK usb $*"; }
# As the person at the screen would, so without a password.
person() { as_user --pipe --wait "$@"; }
# What the device was told before the restart, or a moment ago.
told=/var/lib/crumpet-check-told
set_all() {
  local bad=0
  person timedatectl set-timezone Europe/Berlin || bad=1
  person localectl set-locale LANG=de_DE.UTF-8 || bad=1
  person localectl set-x11-keymap de || bad=1
  person hostnamectl set-hostname living-room || bad=1
  person nmcli connection add type wifi con-name checked ifname '*' ssid checked wifi-sec.key-mgmt wpa-psk wifi-sec.psk not-a-secret || bad=1
  return $bad
}
has_zone() { is "$(date -d @0 +%z)" +0100 && is "$(timedatectl show -P Timezone)" Europe/Berlin; }
# A printer that is not there, added as a person would, is enough to see where it is kept.
add_printer() { person lpadmin -p checked -E -v socket://127.0.0.1:9100 -m raw; }
has_printer() { person lpstat -v checked; }
# Known to systemd, and to what it starts from now on: that is how the desktop gets it.
has_language() { localectl | tee /dev/stderr | grep -q "LANG=$1" && is "$(systemd-run --quiet --pipe --wait locale decimal_point 2>&1)" ,; }
has_keyboard() { localectl | tee /dev/stderr | grep -q "X11 Layout: $1$"; }
has_name() { is "$(cat /proc/sys/kernel/hostname)" living-room; }
# nmcli now and then shows the password as empty while another program asks for it too. So this asks again, and
# after a failure tells whether it is still in the file.
has_network() {
  is "$(nmcli -s -g 802-11-wireless-security.psk connection show checked)" not-a-secret && return
  grep -H ^psk "$networks"/*; journalctl -b --no-pager -o cat -u NetworkManager -n 5; return 1
}
networks=/var/lib/NetworkManager/system-connections
# The lock screen of a desk: tools/checks/desk/lock.sh tries it and leaves a password, and the computer
# must come back locked, as it signs in by itself.
lock_is() { bus call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver GetActive | tee /dev/stderr | grep -qx "b $1"; }
# The first key only brings up the field.
type_on_lock() { echo "CHECK key shift"; sleep $((4 * slower)); echo "CHECK key $* ret"; }
after_restart_locked() {
  check "a restart does not get round the lock" wait_for 60 lock_is true
  # A locked screen goes dark after a minute without a key.
  sleep $((8 * slower)); echo "CHECK key shift"; sleep $((2 * slower))
  echo "CHECK shot locked-after-restart"; sleep 8
  type_on_lock l e t spc m e spc i n
  check "the password opens it after a restart" wait_for 60 lock_is false
}
# The start code of a phone. Nothing can report from inside before it was typed, so check.py looks at the page and
# types it with a finger. If that did not work, nothing here runs any more, and the checks never end.
start_code() { as_user --pipe --wait crumpet-os-start-code "$@"; }
opens_with() { printf %s "$1" | cryptsetup open --test-passphrase --key-file - /dev/disk/by-partlabel/crumpet-data; }
# Not "code": the files in tools/checks share their names with this, and backup.sh has one.
start_digits=4071938265
choose_start_code() {
  # Whoever holds the open phone must not lock its owner out.
  check "the phone has a PIN" as_user --pipe --wait crumpet-os-protect lock-screen choose ask <<< 2580
  check "a start code needs that" is "$(start_code status)" '{"mode": "open", "pins": ["lock-screen"]}'
  no_start_code() { ! printf '%s\n' 1111 $start_digits | start_code choose ask && is "$(jq -r .mode <<< "$(start_code status)")" open; }
  check "  and takes no other one" no_start_code
  check "a start code can be chosen" start_code choose ask < <(printf '%s\n' 2580 $start_digits)
  local said; said=$(cat /tmp/check.out)
  check "the PIN can go again" as_user --pipe --wait crumpet-os-protect lock-screen choose open <<< 2580
  check "there is a recovery key" grep -qxE '[0-9]{30}' <<< "$said"
  check "the phone says that it has a start code" is "$(start_code status)" '{"mode": "ask"}'
  check "the files open with it" opens_with $start_digits
  # 2 is "that is not the key". If it could not be asked, that is no answer.
  not_open() { opens_with crumpet; [ $? = 2 ]; }
  check "and not with what everybody knows" not_open
  echo "CHECK start-code $start_digits"
}
after_start_code() {
  check "the phone still has its start code" is "$(start_code status)" '{"mode": "ask"}'
  check "it waited for somebody" test -e /run/crumpet-os/asked
  check "the start code can be switched off" start_code choose open <<< $start_digits
  check "the files open without one again" opens_with crumpet
}
check_settings() {
  check "the time zone $1" has_zone
  check "the language $1" has_language de_DE.UTF-8
  check "the keyboard $1" has_keyboard de
  check "the device's name $1" has_name
  check "the Wi-Fi password $1" wait_for 30 has_network
}
shell_speaks() { tr '\0' '\n' < "/proc/$(pgrep -u crumpet -x $shell | head -1)/environ" | grep ^LANG= | tee /dev/stderr | grep -qx "LANG=$1"; }
# Market asks for an update by itself, and that fails as long as no release is out.
no_failures() { systemctl --failed --no-legend --plain | grep -v '^crumpet-os-check\.service ' | tee /dev/stderr | { ! grep -q .; }; }

# The first setup, with nothing but arrows and OK, as with a remote.
setup_up() { pgrep -u crumpet -x crumpet-setup; }
setup_gone() { ! setup_up; }
# 10 is the usual size.
has_size() {
  if [ "$edition" = tv ]; then
    grep -x 'size=1.2' /home/crumpet/.config/crumpet-home/settings.conf
  else
    grep '^font=' /home/crumpet/.config/kdeglobals | tee /dev/stderr | grep -q ',12,'
  fi
}
likes() { grep -xF "liked=$1" /home/crumpet/.config/crumpet-home/settings.conf; }
page() { echo "CHECK shot setup-$1"; sleep $((5 * slower)); echo "CHECK key ${*:2}"; sleep $((4 * slower)); }
if [ ! -e $told ]; then
  check "the first setup comes before the shell" wait_for 150 test -e /run/user/1000/crumpet-setup-shown
  if setup_up; then
    # On a slow machine the voice may already offer itself, and the first press only silences it.
    echo "CHECK key shift"
    sleep $((5 * slower))
    page 1-language down down ret # Français
    # Large, then on.
    page 1b-looks down down ret up up ret
    page 2-country down down ret  # Canada, after France and Belgique
    page 3-zone ret               # The first of many
    page 4-keyboard ret           # The machine has one
    # No question about the network, as the cable is in.
    [ "$edition" != tv ] || page 5-phones ret # Only while the app is open, as it was
    # News, on and off again: the checks of the home screen count on Market being first there.
    [ "$edition" != tv ] || {
      page 5-watch down ret
      check "what one likes to watch is kept" wait_for 20 likes tvnews
      echo "CHECK key ret"
      check "and can be taken back" wait_for 20 likes '@Invalid()'
      echo "CHECK key up ret"; sleep $((4 * slower))
    }
    [ "$edition" = tv ] || page 5-lock down ret # No PIN, here and on the next one
    page 6-protection down ret
    page 7-ready ret
    check "the first setup ends" wait_for 30 setup_gone
    check "it set the language" has_language fr_CA.UTF-8
    check "it kept that changes need no PIN" is "$(cat /var/lib/crumpet-os/protection/mode)" open
    check "it set the time zone" grep -E ^America/ <(timedatectl show -P Timezone)
    check "it set the keyboard" has_keyboard ca
    check "it set the size of letters" has_size
  fi
fi
timeout $((300 * slower)) systemctl is-system-running --wait
if [ -e $told ]; then
  check_settings "is still there after a restart"
  # Written anew at each start, so what tools/checks/all/zone.sh saw before the restart says nothing here.
  check "apps are told the time zone after a restart" is "$(cat /etc/timezone)" Europe/Berlin
  check "the first setup does not come again" test ! -e /run/user/1000/crumpet-setup-shown
  check "someone is signed in after a restart" wait_for 120 session
  check "the shell is running after a restart" wait_for 120 shell_up
  [ $edition != desk ] || after_restart_locked
  [ $edition != phone ] || after_start_code
  check "the shell uses the language" shell_speaks de_DE.UTF-8
  sleep $((20 * slower))
  echo "CHECK shot after-restart"; sleep 8
  [ $edition != desk ] || check "the printer is still there after a restart" has_printer
  check "nothing failed to start after a restart" no_failures
  echo "CHECK end"
  exit
fi
check "is the $edition edition" is "$(cat /usr/lib/crumpet-os/edition)" "$edition"
check "is version $version" is "$(. /usr/lib/os-release; echo "$IMAGE_VERSION")" "$version"
check "the system is read-only" refused /usr/check
check "data is on its own partition" is "$(findmnt -no LABEL /var)" crumpet-data
# The top of a subvolume always has this number.
check "each home is a subvolume" is "$(stat -c '%i %U' /var/home /var/home/crumpet | xargs)" "256 root 256 crumpet"
check "the start menu cannot be edited" grep -qx "editor no" "$(bootctl -x)/loader/loader.conf"
check "someone is signed in on the screen" wait_for 120 session
check "the shell is running" wait_for 120 shell_up
check "the shell uses the language that was chosen" shell_speaks fr_CA.UTF-8
[ "$edition" = tv ] || check "it is the $edition shell" wait_for 60 own_shell "${plugin[$edition]}"
sleep $((20 * slower))
echo "CHECK shot home"; sleep 8
# Without a shell, looking for the apps only adds minutes and more red lines.
for app in $(shell_up > /dev/null && echo market browser); do
  as_user --unit=try-$app crumpet-$app
  check "Crumpet ${app^} opens a window" wait_for 90 has_window "$app"
  sleep $((12 * slower))
  check "Crumpet ${app^} stays open" systemctl --machine=crumpet@.host --user is-active try-$app
  echo "CHECK shot $app"; sleep 8
  systemctl --machine=crumpet@.host --user stop try-$app
done
# The apps of others that come with this edition, and a word in the name of their window.
# They are started in English, as that name is another one in the language that was chosen: Kalk
# is "Calculator" in one and "Calculatrice" in the other.
declare -A apps=(
  [desk]="ark:ark elisa:elisa gwenview:gwenview haruna:haruna kate:kate kcalc:kcalc kclock:clock kdeconnect-app:connect kweather:weather okular:okular plasma-systemmonitor:monitor skanpage:skanpage"
  [phone]="calindori:calindori elisa:elisa kalk:calculator kclock:clock koko:koko krecorder:recorder plasma-camera:camera"
)
for app in $(shell_up > /dev/null && echo ${apps[$edition]:-}); do
  as_user --unit="try-${app%:*}" --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en "${app%:*}"
  check "${app%:*} opens a window" wait_for 60 has_window "${app#*:}"
  systemctl --machine=crumpet@.host --user stop "try-${app%:*}"
done
check "the shell is still running" shell_up
if [ "$edition" = tv ]; then
  own_home() { shell_up && ! pgrep -u crumpet -x plasmashell; }
  check "Crumpet's own home screen comes, without anybody choosing it" own_home
  check "nor was anything written down for it" test ! -e /home/crumpet/.config/crumpet-home/chosen
  # polkit is asked for something that needs a password. Nobody has one, so our program says no at
  # once. Without a program to ask, polkit answers something else, and Plasma's would wait.
  asks() { LC_ALL=C timeout $((20 * slower)) pkcheck -u --action-id org.freedesktop.policykit.exec --process "$(pgrep -u crumpet -x crumpet-home)" 2>&1 | tee /dev/stderr | grep -q "^Not authorized"; }
  check "it is what asks for a PIN" wait_for 30 asks
  as_user --unit=try-own crumpet-market
  check "Crumpet Market opens a window from it" wait_for 90 has_window market
  fills() { is "$(bus call org.kde.KWin /Scripting org.kde.kwin.Scripting isScriptLoaded s crumpet-tv)" "b true"; }
  check "windows of other apps fill the TV" fills
  sleep 12
  echo "CHECK shot own-market"; sleep 8
  check "Crumpet's own home screen is still running" own_home
  # There is no TV or Bluetooth here, so only that what they need is there and allowed.
  remote_keys() { systemd-hwdb query evdev:input:b001Ev0000p0000e0000 | tee /dev/stderr | grep -q "KEYBOARD_KEY_0d=esc"; }
  check "the keys of a TV's own remote are known" remote_keys
  check "Bluetooth starts with the TV" systemctl is-enabled bluetooth.service
  check "the program for USB adapters is there" test -x /usr/bin/inputattach
  adapter() { as_user --pipe --wait systemctl --system --no-ask-password "$@"; }
  check "the home screen may start one" adapter start --no-block crumpet-cec-adapter@ttyACM9.service
  check "and stop it" adapter stop crumpet-cec-adapter@ttyACM9.service
  not_others() { ! adapter stop NetworkManager.service; }
  check "but not stop anything else" not_others
  # Plasma Bigscreen, which a person can choose, and the way back.
  as_user --wait crumpet-home-switch bigscreen
  check "Plasma Bigscreen comes when it is chosen" wait_for 90 bigscreen_up
  check "it is Bigscreen" wait_for 60 own_shell bigscreen
  sleep 20
  echo "CHECK shot bigscreen"; sleep 8
  # Plasma may not take the first try if it has only just come.
  to_own() {
    local _
    for _ in 1 2 3; do
      as_user --wait crumpet-home-switch crumpet
      wait_for 30 own_home && return
      # Ours may only be slow. Asked again, it would start anew.
      pgrep -u crumpet -x plasmashell || break
    done
    wait_for 60 own_home
  }
  check "Crumpet's own home screen comes back" to_own
  # Killed as often as makes it give up. The PIN of children would keep Bigscreen away, and there are none yet.
  stops() { local old; for _ in {1..4}; do wait_for 60 own_home || return 1; old=$(pgrep -u crumpet -x crumpet-home); kill -s KILL "$old" || return 1; wait_for 30 gone "$old" || return 1; done; }
  gone() { [ ! -e "/proc/$1" ]; }
  check "Crumpet's own home screen can be made to stop" stops
  check "Plasma Bigscreen comes when it keeps stopping" wait_for 90 bigscreen_up
  check "Crumpet's own home screen comes when it is asked for again" to_own
  sleep 20
fi
# Here check.py puts the files of checks/all and checks/EDITION. New checks go there, not here.
# PARTS
check "nothing failed to start" no_failures
check "X11 was not started" no_x11
check "the early start leaves the network alone" no_network_early
echo "CHECK log"
systemd-analyze
journalctl -b -p warning --no-pager | tail -150
# Last, because it changes the device, and what is above should see it as it comes.
check "settings can be changed without a password" set_all
check_settings "can be set"
if [ $edition = desk ]; then
  check "a printer can be added without a password" add_printer
  check "the printer is there" has_printer
fi
[ $edition != phone ] || choose_start_code
touch $told
systemctl reboot
