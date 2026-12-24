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
no_failures() { systemctl --failed --no-legend --plain | tee /dev/stderr | { ! grep -q .; }; }

timeout 300 systemctl is-system-running --wait
check "is the $edition edition" is "$(cat /usr/lib/crumpet-os/edition)" "$edition"
check "is version $version" is "$(. /usr/lib/os-release; echo "$IMAGE_VERSION")" "$version"
check "the system is read-only" refused /usr/check
check "data is on its own partition" is "$(findmnt -no LABEL /var)" crumpet-data
check "someone is signed in on the screen" wait_for 120 session
check "the shell is running" wait_for 120 shell_up
check "it is the $edition shell" wait_for 60 own_shell "${plugin[$edition]}"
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
# Made for a 4K screen and a graphics chip, so here it is told that this small one will do. A
# virtual machine draws without a chip: that it finds itself too slow is as good an answer.
upscaler() { bus call org.kde.KWin /Effects org.kde.kwin.Effects "$1" s crumpet_upscaler; }
upscaler_says() { bus call org.kde.KWin /Upscaler io.github.oncrumpet.Upscaler state | tee /dev/stderr | grep -q "$1"; }
if [ "$edition" != phone ] && shell_up > /dev/null; then
  check "the upscaler is off until someone wants it" is "$(upscaler isEffectLoaded)" "b false"
  as_user --wait kwriteconfig6 --file kwinrc --group Effect-crumpet_upscaler --key SmallestScreen 100
  as_user --wait kwriteconfig6 --file kwinrc --group Effect-crumpet_upscaler --key SideBySide true
  check "the upscaler can be switched on" is "$(upscaler loadEffect)" "b true"
  upscaler reconfigureEffect # KWin reads the two settings above again only when told to.
  as_user --unit=try-video crumpet-browser --url=http://10.0.2.2:8001/video.html
  check "the upscaler notices a video" wait_for 90 upscaler_says 'video\\":true'
  sleep 10
  check "the filters work" upscaler_says 'broken\\":false'
  # GitHub's machines have no graphics chip, so there it may be right to give up.
  check "the upscaler enlarges it, or finds the chip too slow" upscaler_says 'enlarging\\":true\|tooSlow\\":true'
  echo "CHECK shot video"; sleep 8
  systemctl --machine=crumpet@.host --user stop try-video
  check "the upscaler can be switched off" upscaler unloadEffect
  if [ "$edition" = tv ]; then
    as_user --unit=try-page plasma-bigscreen-settings -m kcm_mediacenter_crumpet_upscaler
    sleep 15
    check "the upscaler's page in the settings opens" grep -q kcm_mediacenter_crumpet_upscaler.so "/proc/$(pgrep -u crumpet -f plasma-bigscreen-settings | head -1)/maps"
    echo "CHECK shot upscaler-settings"; sleep 8
    systemctl --machine=crumpet@.host --user stop try-page
  fi
fi
check "the shell is still running" shell_up
check "nothing failed to start" no_failures
check "X11 was not started" no_x11
check "the early start leaves the network alone" no_network_early
echo "CHECK log"
systemd-analyze
journalctl -b -p warning --no-pager | tail -150
echo "CHECK end"
