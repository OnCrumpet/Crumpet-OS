#!/bin/bash
# Runs inside a started image, put there by check.py from outside. Reports on the
# port check.py added: "CHECK ok|FAIL what" for each check, "CHECK shot NAME" when there is something
# to take a picture of, "CHECK differ ONE OTHER" when two pictures should not show the same,
# "CHECK key KEY..." for keys to press, and "CHECK end" last. On a phone also "CHECK modem ..." for
# what the pretend modem should do (see modem.py), and "CHECK modem-did ..." for what it should have
# been asked. It runs twice, with a restart between.
edition=$1 version=$2 slower=$3
exec > /dev/virtio-ports/crumpet.check 2>&1
check() { local what=$1; shift; if "$@" > /tmp/check.out 2>&1; then echo "CHECK ok $what"; else echo "CHECK FAIL $what"; cat /tmp/check.out; fi; }
wait_for() { local end=$((SECONDS + $1 * slower)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 2; done; }
as_user() { systemd-run --machine=crumpet@.host --user --quiet --collect "$@"; }
bus() { as_user --pipe --wait busctl --user "$@"; }
is() { echo "$1"; [ "$1" = "$2" ]; }
refused() { ! touch "$1"; }
session() { loginctl list-sessions --no-legend | grep -q 'crumpet.*seat0'; }
shell_up() { pgrep -u crumpet -x plasmashell && pgrep -u crumpet kwin_wayland; }
# KDE's shells are one program. What tells them apart is which plugins it has loaded.
own_shell() { grep -o "/usr/lib/qt6/.*" "/proc/$(pgrep -u crumpet -x plasmashell | head -1)/maps" | sort -u | tee /dev/stderr | grep -q "$1"; }
declare -A plugin=([tv]=bigscreen [phone]=mobileshell [desk]=taskmanager)
has_window() { bus call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s "$1" | tee /dev/stderr | grep -qi "$1"; }
# It once got stuck there, and held the start up for a minute and a half.
no_network_early() { journalctl -b --no-pager -o cat -t systemd-networkd | tee /dev/stderr | { ! grep -q .; }; }
# A screen for X11 programs, Xwayland, is something else and keeps no such log.
no_x11() { [ ! -e /var/log/Xorg.0.log ]; }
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
has_network() { is "$(nmcli -s -g 802-11-wireless-security.psk connection show checked)" not-a-secret; }
check_settings() {
  check "the time zone $1" has_zone
  check "the language $1" has_language de_DE.UTF-8
  check "the keyboard $1" has_keyboard de
  check "the device's name $1" has_name
  check "the Wi-Fi password $1" has_network
}
shell_speaks() { tr '\0' '\n' < "/proc/$(pgrep -u crumpet -x plasmashell | head -1)/environ" | grep ^LANG= | tee /dev/stderr | grep -qx "LANG=$1"; }
# Market asks for an update by itself, and that fails as long as no release is out.
no_failures() { systemctl --failed --no-legend --plain | grep -v '^crumpet-os-check\.service ' | tee /dev/stderr | { ! grep -q .; }; }

# The first setup, with nothing but arrows and OK, as with a remote.
setup_up() { pgrep -u crumpet -x crumpet-setup; }
setup_gone() { ! setup_up; }
page() { echo "CHECK shot setup-$1"; sleep $((5 * slower)); echo "CHECK key ${*:2}"; sleep $((4 * slower)); }
if [ ! -e $told ]; then
  check "the first setup comes before the shell" wait_for 150 test -e /run/user/1000/crumpet-setup-shown
  if setup_up; then
    sleep $((5 * slower))
    page 1-language down down ret # Français
    page 2-country down down ret  # Canada, after France and Belgique
    page 3-zone ret               # The first of many
    [ "$edition" = phone ] || page 4-keyboard ret
    page 5-network ret            # The cable is in
    page 6-ready ret
    check "the first setup ends" wait_for 30 setup_gone
    check "it set the language" has_language fr_CA.UTF-8
    check "it set the time zone" grep -E ^America/ <(timedatectl show -P Timezone)
    [ "$edition" = phone ] || check "it set the keyboard" has_keyboard ca
  fi
fi
timeout $((300 * slower)) systemctl is-system-running --wait
if [ -e $told ]; then
  check_settings "is still there after a restart"
  check "the first setup does not come again" test ! -e /run/user/1000/crumpet-setup-shown
  check "someone is signed in after a restart" wait_for 120 session
  check "the shell is running after a restart" wait_for 120 shell_up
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
check "it is the $edition shell" wait_for 60 own_shell "${plugin[$edition]}"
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
  [desk]="ark:ark elisa:elisa gwenview:gwenview haruna:haruna kate:kate kcalc:kcalc kdeconnect-app:connect okular:okular plasma-systemmonitor:monitor skanpage:skanpage"
  [phone]="calindori:calindori elisa:elisa kalk:calculator kclock:clock koko:koko krecorder:recorder kweather:weather plasma-camera:camera"
)
for app in $(shell_up > /dev/null && echo ${apps[$edition]:-}); do
  as_user --unit="try-${app%:*}" --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en "${app%:*}"
  check "${app%:*} opens a window" wait_for 60 has_window "${app#*:}"
  systemctl --machine=crumpet@.host --user stop "try-${app%:*}"
done
check "the shell is still running" shell_up
if [ "$edition" = tv ]; then
  # Our own home screen, which a person can choose, and the way back.
  own_home() { pgrep -u crumpet -x crumpet-home && ! pgrep -u crumpet -x plasmashell; }
  as_user --wait crumpet-home-switch crumpet
  check "Crumpet's own home screen starts" wait_for 90 own_home
  sleep 15
  echo "CHECK shot own-home"; sleep 8
  as_user --unit=try-own crumpet-market
  check "Crumpet Market opens a window from it" wait_for 90 has_window market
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
  as_user --wait crumpet-home-switch bigscreen
  check "Plasma Bigscreen comes back" wait_for 90 shell_up
  sleep 20
  echo "CHECK shot home-again"; sleep 8
fi
if [ "$edition" = phone ]; then
  # Calls, texts and contacts, with ModemManager and a pretend modem. The number is one of those
  # that are never given to anybody.
  someone=+16135550123
  app() { local name=$1; shift; bus call "org.kde.telephony.$name" "/org/kde/telephony/$name/tel/mm" "org.kde.telephony.$name" "$@"; }
  texts() { bus call org.kde.spacebar.Daemon /Daemon org.kde.spacebar.Daemon "$@"; }
  on_network() { person mmcli -m any --output-keyvalue | tee /dev/stderr | grep -Eq "^modem.generic.state +: (registered|connected)"; }
  calls() { person mmcli -m any --voice-list-calls | tee /dev/stderr | grep -q "$1"; }
  no_calls() { ! calls "(active)\|(ringing-in)\|(dialing)"; }
  this_call() { person mmcli -m any --voice-list-calls | grep "$1" | grep -o "/org/[^ ]*" | tail -1; }
  modem() { person mmcli -L | grep -o "/org/[^ ]*"; }
  got_text() { texts messagesForNumber assi 1 "$someone" "" 0 | tee /dev/stderr | grep -q "$1"; }
  knows_name() { app ContactUtils displayString s "$someone" | tee /dev/stderr | grep -q "Mina Okafor"; }
  show() { # NAME WINDOW PROGRAM... opens an app, for a picture
    local name=$1 window=$2; shift 2
    as_user --unit="try-$name" "$@"
    check "the app for $name opens a window" wait_for 90 has_window "$window"
    sleep $((8 * slower))
    echo "CHECK shot $name"; sleep 8
  }
  close() { systemctl --machine=crumpet@.host --user stop "try-$1"; }
  # The log at the end holds only its last lines, so here is where it crashed.
  never_crashed() { ! coredumpctl info --no-pager "$1" 2>/dev/null | sed -n '1,60{s/^ *//;p}' | tee /dev/stderr | grep -q .; }
  # Someone the phone knows, kept the way Phonebook keeps them.
  person bash -c 'mkdir -p ~/.local/share/kpeoplevcard && printf "%s\r\n" BEGIN:VCARD VERSION:3.0 "N:Okafor;Mina;;;" \
    "FN:Mina Okafor" "TEL;TYPE=CELL:+16135550123" END:VCARD > ~/.local/share/kpeoplevcard/mina.vcf'
  check "the modem is found and on its network, with nobody's help" wait_for 60 on_network
  check "a number has its name" wait_for 30 knows_name
  show contacts phonebook plasma-phonebook; close contacts

  echo "CHECK modem text $someone Are you there?"
  check "a text arrives" wait_for 30 got_text "Are you there?"
  check "a text can be sent" texts sendMessage sssasx "$someone" check1 "Yes, à 6 h" 0 0
  echo "CHECK modem-did sent $someone Yes, à 6 h"
  show texts spacebar spacebar; close texts

  show calls dialer plasma-dialer
  check "someone can be called" app CallUtils dial ss "$(modem)" "$someone"
  echo "CHECK modem-did answered by $someone"
  check "they answer" wait_for 30 calls "(active)"
  sleep $((4 * slower))
  echo "CHECK shot in-a-call"; sleep 8
  check "one can hang up" app CallUtils hangUp ss "$(modem)" "$(this_call "(active)")"
  echo "CHECK modem-did ends $someone"
  close calls

  echo "CHECK modem ring $someone"
  check "the phone rings" wait_for 30 calls "(ringing-in)"
  sleep $((4 * slower))
  echo "CHECK shot ringing"; sleep 8
  echo "CHECK modem hangup"
  check "it stops when they give up" wait_for 30 no_calls

  loginctl lock-sessions
  sleep $((8 * slower))
  echo "CHECK shot locked"; sleep 8
  # The picture below is black, and so fails, if a call does not turn the screen on again.
  check "the screen can be turned off" person kscreen-doctor --dpms off
  echo "CHECK modem ring $someone"
  check "the phone rings while it is locked" wait_for 30 calls "(ringing-in)"
  sleep $((10 * slower))
  echo "CHECK shot ringing-locked"; sleep 8
  echo "CHECK differ locked ringing-locked"
  check "the call can be taken" app CallUtils accept ss "$(modem)" "$(this_call "(ringing-in)")"
  echo "CHECK modem-did answers $someone"
  # A locked phone that nobody touches turns its screen off, also in a call.
  person kscreen-doctor --dpms on
  sleep $((4 * slower))
  echo "CHECK shot in-a-call-locked"; sleep 8
  echo "CHECK differ locked in-a-call-locked"
  echo "CHECK modem hangup"
  check "the call ends when they hang up" wait_for 30 no_calls
  loginctl unlock-sessions
  systemctl --machine=crumpet@.host --user stop "app-org.kde.plasma.dialer*" 2>/dev/null
  check "the shell is still running after the calls" shell_up
  for program in $(grep -v "\.so$" /usr/lib/crumpet-os/made-here); do
    check "${program##*/} never crashed" never_crashed "$program"
  done
fi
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
touch $told
systemctl reboot
