#!/bin/bash
# Runs inside a started image, put there by check.py from outside. Reports on the
# port check.py added: "CHECK ok|FAIL what" for each check, "CHECK shot NAME" when there is something
# to take a picture of, and "CHECK end" last.
edition=$1 version=$2
exec > /dev/virtio-ports/crumpet.check 2>&1
check() { local what=$1; shift; if "$@" > /tmp/check.out 2>&1; then echo "CHECK ok $what"; else echo "CHECK FAIL $what"; cat /tmp/check.out; fi; }
wait_for() { local end=$((SECONDS + $1)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 2; done; }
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
# Only the first of them is KDE's. The other makes it come up the first time.
keyboard_ready() { pgrep -u crumpet -x plasma-keyboard && systemctl --machine=crumpet@.host --user is-active crumpet-os-keyboard; }
no_failures() { systemctl --failed --no-legend --plain | tee /dev/stderr | { ! grep -q .; }; }

timeout 300 systemctl is-system-running --wait
check "is the $edition edition" is "$(cat /usr/lib/crumpet-os/edition)" "$edition"
check "is version $version" is "$(. /usr/lib/os-release; echo "$IMAGE_VERSION")" "$version"
check "the system is read-only" refused /usr/check
check "data is on its own partition" is "$(findmnt -no LABEL /var)" crumpet-data
check "someone is signed in on the screen" wait_for 120 session
check "the shell is running" wait_for 120 shell_up
check "it is the $edition shell" wait_for 60 own_shell "${plugin[$edition]}"
check "a link opens in Crumpet Browser" is "$(as_user --pipe --wait xdg-mime query default x-scheme-handler/https)" io.github.oncrumpet.browser.desktop
[ "$edition" != tv ] || check "a keyboard is ready to come up on the screen" wait_for 60 keyboard_ready
# A TV begins with the welcome, which is over everything else until someone has been through it.
if [ "$edition" = tv ]; then
  check "the welcome opens on the first start" wait_for 60 has_window "Device setup"
  sleep 10
  echo "CHECK shot welcome"; sleep 8
  as_user --pipe --wait mkdir -p /home/crumpet/.config
  as_user --pipe --wait touch /home/crumpet/.config/crumpet-setup-done
  systemctl --machine=crumpet@.host --user stop crumpet-setup
fi
sleep 20
echo "CHECK shot home"; sleep 8
# Without a shell, looking for the apps only adds minutes and more red lines.
for app in $(shell_up > /dev/null && echo market browser); do
  as_user --unit=try-$app crumpet-$app
  check "Crumpet ${app^} opens a window" wait_for 90 has_window "$app"
  sleep 12
  check "Crumpet ${app^} stays open" systemctl --machine=crumpet@.host --user is-active try-$app
  echo "CHECK shot $app"; sleep 8
  systemctl --machine=crumpet@.host --user stop try-$app
done
check "the shell is still running" shell_up
check "nothing failed to start" no_failures
check "X11 was not started" no_x11
check "the early start leaves the network alone" no_network_early
echo "CHECK log"
systemd-analyze
journalctl -b -p warning --no-pager | tail -150
echo "CHECK end"
