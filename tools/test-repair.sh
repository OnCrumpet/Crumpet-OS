#!/bin/bash
# test-repair.sh
# Checks what the repair screen offers and does, in seconds and without a virtual machine. The script is
# the real one. Its screen, the disk and systemd are made up, in a folder of its own. Needs root and jq.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
export WORK=$work; mkdir "$work"/{bin,lib}
stub() { cat > "$work/$1"; chmod +x "$work/$1"; }
# Shows nothing, and presses what is in "presses", one line for each page. Without any, it is off.
stub lib/crumpet-repair-screen <<'S'
#!/bin/bash
exec 3< "$WORK/presses"
while read -r line; do
  echo "$line" >> "$WORK/pages"
  [ "$line" != busy ] || { busy=1; continue; }
  [ "$line" = show ] || continue
  [ -z "${busy:-}" ] || { busy=; continue; } # There is nothing to press on it.
  read -r answer <&3 || exit 3
  echo "$answer"
done
S
stub lib/updater <<< $'#!/bin/bash\nagain() { :; } # Is looked for.\n[ "$1" = status ] && cp "$WORK/status" "$WORK/run/status" || echo "updater $*" >> "$WORK/did"'
stub lib/leaves-traces <<< $'#!/bin/bash\n[ -e "$WORK/traces" ]'
stub lib/on-trial <<< $'#!/bin/bash\n[ -e "$WORK/trial" ]'
stub lib/protect <<< $'#!/bin/bash\necho "protect $*" >> "$WORK/did"; [ "$1" = forget ] || [ -e "$WORK/right" ] || { echo "That is not the PIN."; exit 1; }'
stub bin/systemctl <<'S'
#!/bin/bash
echo "systemctl $*" >> "$WORK/did"
case $* in
  *reboot | *poweroff) pkill -TERM -f "^/bin/bash $WORK/lib/repair" ;; # There it ends.
  "start crumpet-os-check.service") [ ! -e "$WORK/offline" ] || { echo "The update server could not be reached." > "$WORK/run/error"; exit 1; } ;;
  *ActiveState*) echo failed ;;
  *Result*) [ ! -e "$WORK/newer" ] || echo success ;;
  *"--no-block crumpet-os-install"*) echo "There is no newer version." > "$WORK/run/error" ;;
esac
S
for one in udevadm bootctl mount btrfs journalctl; do stub bin/$one <<< $'#!/bin/bash\nexit 0'; done
stub bin/findmnt <<< $'#!/bin/bash\necho btrfs'
stub bin/sleep <<< $'#!/bin/bash\necho "sleep $1" >> "$WORK/did"; [ "$1" != infinity ] || pkill -TERM -f "^/bin/bash $WORK/lib/repair"; exec /usr/bin/sleep 0.01'
stub bin/sync <<< $'#!/bin/bash\n[ ! -e "$WORK/hangs" ] || exec /usr/bin/sleep 300'
stub bin/stat <<< $'#!/bin/bash\ncase $* in *%a*) if [ -e "$WORK/before" ]; then cat "$WORK/before"; rm "$WORK/before"; else cat "$WORK/free"; fi | sed "s/$/ * 1048576/" ;; *) exec /usr/bin/stat "$@" ;; esac'
sed "s,/usr/lib/crumpet-os,$work/lib,g; s,/run/crumpet-os,$work/run,g; s,/var/lib/crumpet-os,$work/data,g; s,/var/home,$work/home,g
     s,/var/lib/sddm/,,; s,/etc/initrd-release,$work/initrd,g; s,/sys/fs/cgroup,$work/cgroup,g" "$top/repair/repair" > "$work/lib/repair"
export PATH=$work/bin:$PATH
chmod 755 "$work" "$work/lib/repair"

failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: $2, not $3"; failed=1; }; }
device() { # a home with settings of its own, and everything works
  rm -rf "$work"/{run,data,home,cgroup,initrd,traces,offline,hangs,did,pages,presses}
  mkdir -p "$work"/{run,data/protection,cgroup/user.slice,home/one}; touch "$work/did"
  mkdir -p "$work"/home/one/{.config/{crumpet-home,crumpet-phone,kwin},.cache/shaders,.var/app/x/{cache,data},Pictures}
  local home=$work/home/one
  echo crumpet > "$home/.config/crumpet-home/chosen"; echo crumpet > "$home/.config/crumpet-phone/chosen"
  echo mine > "$home/.config/crumpet-home/tiles"; echo lock > "$home/.config/kscreenlockerrc"
  echo x > "$home/.config/kwinrc"; echo x > "$home/.cache/shaders/x"; echo x > "$home/.var/app/x/cache/x"; echo x > "$home/.var/app/x/data/x"; echo x > "$home/Pictures/x"
  chown -R 1000:1000 "$home"
  echo "populated 0" > "$work/cgroup/user.slice/cgroup.events"
  echo '{"running":"1","previous":null,"went_back_from":null}' > "$work/status"; echo 5000 > "$work/free"
}
# repair WHY PRESS...: what it does then. Ends by itself when nothing more is pressed.
repair() { printf '%s\n' "${@:2}" > "$work/presses"; [ $# -gt 1 ] || : > "$work/presses"; timeout 60 "$work/lib/repair" "$1" > "$work/log" 2>&1; } 2>/dev/null
did() { grep -c -- "$1" "$work/did"; }
shown() { grep -cF -- "$1" "$work/pages"; }
kept() { (cd "$work/home/one" && cat "$@" 2>/dev/null | xargs); }

device; repair no-home fresh yes
is "fresh settings" "$(did reboot) $(ls "$work"/home/one/.config/kwinrc "$work"/home/one/.config/crumpet-home/tiles 2>/dev/null | wc -l)" "1 0"
is "  the old ones are kept" "$(kept "$work"/home/one/.before-repair/*/.config/{kwinrc,crumpet-home/tiles})" "x mine"
is "  it is the same home screen, and it locks as before" "$(kept .config/{crumpet-home/chosen,crumpet-phone/chosen,kscreenlockerrc})" "crumpet crumpet lock"
is "  as the person" "$(stat -c %u "$work/home/one/.config/crumpet-home/chosen")" 1000
device; rm -r "$work/home/one/.config/crumpet-home"; ln -s "$work/data" "$work/home/one/.config/crumpet-home"; echo root > "$work/data/chosen"
repair no-home fresh yes; is "  also when it is a link" "$(did reboot) $(kept .config/crumpet-home/chosen)" "1 root"
device; rm -r "$work/home/one/.cache"; mkdir "$work/home/one/.cache" # which belongs to root
repair no-home fresh yes cancel; is "one that stops half way keeps them as well" "$(shown "could not be moved") $(kept .config/{crumpet-home/chosen,crumpet-phone/chosen,kscreenlockerrc})" "1 crumpet crumpet lock"
device; echo file > "$work/home/one/.before-repair"; repair no-home fresh yes cancel
is "when they cannot be moved, it says so" "$(shown "could not be moved") $(kept .config/kwinrc)" "1 x"

device; repair no-home cancel; is "there is room" "$(shown "disk is full")" 0
echo 50 > "$work/free"; repair no-home room cancel
is "a full disk is told, also after it" "$(shown "disk is full") $(shown "too little room")" "2 1"
is "  what apps can get again goes, and nothing else" "$(cd "$work/home/one" && find . -type f -name x | sort | xargs)" "./.var/app/x/data/x ./Pictures/x"
rm "$work"/{did,pages}; echo 5000 > "$work/free"; echo 50 > "$work/before"; repair no-home room; is "  and with room again it restarts" "$(did reboot) $(shown "too little room")" "1 0"; rm -f "$work/before"
device; mkdir "$work/data/theirs"; echo x > "$work/data/theirs/x"; chown -R 1000 "$work/data/theirs"; rm -r "$work/home/one/.cache"; ln -s "$work/data/theirs" "$work/home/one/.cache"
echo 50 > "$work/free"; repair no-home room cancel; is "  not through a link" "$(ls "$work/data/theirs")" x

device; repair no-home; is "without a screen it starts again after five minutes" "$(did "sleep 300") $(did reboot)" "1 1"
device; repair start; is "  before the home screen it goes on" "$? $(did reboot)" "1 0"
device; touch "$work/initrd"; echo '{"running":"1","previous":null,"went_back_from":"2"}' > "$work/status"; repair emergency
is "  and uses the other version when this one cannot be opened" "$(did "updater again changes") $(did reboot)" "1 1"
rm "$work"/{did,pages}; repair emergency left; is "with a screen that also happens by itself" "$(shown "countdown 60 left") $(did "updater again changes")" "1 1"
device; touch "$work/initrd"; echo '{"running":"1","previous":"0","went_back_from":null}' > "$work/status"; repair emergency back
is "  or the version before" "$(shown "countdown 60 back") $(did "updater rollback")" "1 1"

device; touch "$work/hangs"; repair no-home again; is "a disk that does not answer does not hold up a restart" "$(did reboot)" 1
pkill -f "sleep 300"

device; touch "$work/offline"; repair no-home newer cancel; is "without a network it says so" "$(shown "could not be reached") $(did "no-block crumpet-os-install")" "1 0"
device; repair no-home newer cancel; is "  and otherwise that there is nothing newer" "$(shown "There is no newer version to use")" 1

device; touch "$work/newer"; repair no-home newer; is "  and restarts with one" "$(did reboot)" 1; rm "$work/newer"
device; repair no-home off; is "turning off" "$(did poweroff)" 1
device; touch "$work/trial"; repair emergency; is "a version on trial goes back by itself, without a page" "$(ls "$work/pages" 2>/dev/null) $(did "sleep infinity")" " 1"; rm "$work/trial"

guarded() { device; echo ask > "$work/data/protection/mode"; echo "${1:-}" > "$work/status"; }
two='{"running":"1","previous":"0","went_back_from":null}'
guarded "$two"; repair no-home back "pin 1111" cancel cancel; is "going back asks for the PIN" "$(shown "Enter the owner PIN") $(did "updater rollback")" "2 0"
guarded "$two"; touch "$work/right"; repair no-home back "pin 2580"; is "  and works with it" "$(did "updater rollback") $(did reboot)" "1 1"; rm "$work/right"
guarded "$two"; touch "$work/initrd"; repair emergency back; is "  when this version cannot be opened it does not ask" "$(shown "Enter the owner PIN") $(did "updater rollback")" "0 1"
guarded; repair no-home erase yes "pin 1111" cancel cancel; is "erasing asks for the PIN" "$(shown "Enter the owner PIN") $(did crumpet-os-reset)" "2 0"
guarded; touch "$work/right"; repair no-home erase yes "pin 2580"; is "  and works with it" "$(did crumpet-os-reset)" 1; rm "$work/right"
guarded; repair no-home forgot yes cancel cancel; is "a forgotten PIN stays when the hour is cancelled" "$(shown "wait 3600") $(did "protect forget")" "1 0"
guarded; mkdir "$work/data/protection/needed-by"; echo x > "$work/data/protection/needed-by/family"
repair no-home erase yes forgot yes cancel cancel; is "  with children too" "$(shown "wait 3600") $(did "protect forget") $(did crumpet-os-reset)" "1 0 0"
rm "$work/pages"; repair no-home erase yes forgot yes go; is "  and after it everything is erased" "$(shown "wait 3600") $(did "protect forget") $(did crumpet-os-reset)" "1 0 1"
device; echo ask > "$work/data/protection/mode"; repair no-home forgot yes go cancel; is "a forgotten PIN" "$(shown "wait 3600") $(did "protect forget")" "1 1"
device; echo ask > "$work/data/protection/mode"; echo "populated 1" > "$work/cgroup/user.slice/cgroup.events"
repair no-home erase yes cancel; is "  not while a program of the person runs" "$(shown "Forgot the PIN") $(did "protect forget")" "0 0"
is "  though it is told to end" "$(cat "$work/cgroup/user.slice/cgroup.kill")" 1
is "nobody can sign in meanwhile, but afterwards" "$(grep -oE "(un)?mask" "$work/did" | xargs)" "mask unmask"

device; repair no-home erase cancel; is "most disks can wipe what is erased" "$(shown "cannot wipe itself")" 0
touch "$work/traces"; repair no-home erase cancel; is "  one that cannot is told" "$(shown "cannot wipe itself")" 1

[ $failed = 0 ] && echo "All as it should be." || echo "Something failed."
exit $failed
