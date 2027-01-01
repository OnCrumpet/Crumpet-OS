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
# Like the real one it can only choose what is on the page.
stub lib/crumpet-repair-screen <<'S'
#!/bin/bash
exec 3< "$WORK/presses"
while IFS= read -r line; do
  echo "$line" >> "$WORK/pages"
  case $line in
    title\ *) offered=" " busy= ;;
    item\ *) id=${line#item }; offered+="${id%%$'\t'*} " ;;
    countdown\ * | wait\ *) id=${line#* * }; offered+="${id%%$'\t'*} " ;;
    pin) offered+="pin " ;;
    busy) busy=1 ;; # There is nothing to press on it.
  esac
  [ "$line" = show ] && [ -z "$busy" ] || continue
  read -r answer <&3 || exit 3
  [[ $offered == *" ${answer%% *} "* ]] || { echo "$answer" >> "$WORK/not-offered"; exit 3; }
  echo "$answer"
done
S
stub lib/updater <<< $'#!/bin/bash\nagain() { :; } # Is looked for.\n[ "$1" = status ] && cp "$WORK/status" "$WORK/run/status" || echo "updater $*" >> "$WORK/did"'
stub lib/data <<< $'#!/bin/bash\necho "data $*" >> "$WORK/did"; [ ! -e "$WORK/locked" ]'
stub lib/on-trial <<< $'#!/bin/bash\n[ -e "$WORK/trial" ]'
stub lib/protect <<< $'#!/bin/bash\necho "protect $*" >> "$WORK/did"; [ "$1" = forget ] || { read -r pin; [ "$pin" = 2580 ]; } || { echo "That is not the PIN."; exit 1; }'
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
stub bin/findmnt <<< $'#!/bin/bash\n[ -e "$WORK/no-data" ] || echo btrfs'
stub bin/sleep <<< $'#!/bin/bash\necho "sleep $1" >> "$WORK/did"; [ "$1" != infinity ] || pkill -TERM -f "^/bin/bash $WORK/lib/repair"; exec /usr/bin/sleep 0.01'
stub bin/sync <<< $'#!/bin/bash\n[ ! -e "$WORK/hangs" ] || { echo $$ > "$WORK/hanging"; exec /usr/bin/sleep 300; }'
stub bin/stat <<< $'#!/bin/bash\ncase $* in *%a*) if [ -e "$WORK/before" ]; then cat "$WORK/before"; rm "$WORK/before"; else cat "$WORK/free"; fi | sed "s/$/ * 1048576/" ;; *) exec /usr/bin/stat "$@" ;; esac'
sed "s,/usr/lib/crumpet-os,$work/lib,g; s,/run/crumpet-os,$work/run,g; s,/var/lib/crumpet-os,$work/data,g; s,/var/home,$work/home,g
     s,/var/lib/sddm/,,; s,/etc/initrd-release,$work/initrd,g; s,/sys/fs/cgroup,$work/cgroup,g" "$top/repair/repair" > "$work/lib/repair"
export PATH=$work/bin:$PATH
chmod 755 "$work" "$work/lib/repair"

failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: $2, not $3"; failed=1; }; }
device() { # a home with settings of its own, and everything works
  rm -rf "$work"/{run,data,home,cgroup,initrd,locked,no-data,offline,hangs,did,pages,presses}
  mkdir -p "$work"/{run,data/protection,cgroup/user.slice,home/one}; touch "$work/did"
  mkdir -p "$work"/home/one/{.config/{crumpet-home,crumpet-phone,kwin},.cache/shaders,.var/app/x/{cache,data},Pictures}
  local home=$work/home/one
  echo crumpet > "$home/.config/crumpet-home/chosen"; echo crumpet > "$home/.config/crumpet-phone/chosen"
  echo mine | tee "$home/.config/crumpet-home/tiles" > "$home/.config/crumpet-phone/tiles"; echo lock > "$home/.config/kscreenlockerrc"
  echo x > "$home/.config/kwinrc"; echo x > "$home/.cache/shaders/x"; echo x > "$home/.var/app/x/cache/x"; echo x > "$home/.var/app/x/data/x"; echo x > "$home/Pictures/x"
  local child=$home/.local/share/crumpet-children/c1; mkdir -p "$child"/{.cache/flatpak,.var/app/x/{cache,data}} "$home/.local/share/crumpet-home"
  echo saved | tee "$child/.var/app/x/data/x" "$child/.var/app/x/cache/x" "$child/.cache/flatpak/x" > "$home/.local/share/crumpet-home/x"
  chown -R 1000:1000 "$home"
  echo "populated 0" > "$work/cgroup/user.slice/cgroup.events"
  echo '{"running":"1","previous":null,"went_back_from":null}' > "$work/status"; echo 5000 > "$work/free"
}
# repair WHY PRESS...: what it does then. Ends by itself when nothing more is pressed.
repair() { printf '%s\n' "${@:2}" > "$work/presses"; [ $# -gt 1 ] || : > "$work/presses"; timeout 60 "$work/lib/repair" "$1" > "$work/log" 2>&1
  local ended=$?; [ ! -e "$work/not-offered" ] || { echo "FAIL  not on the page: $(cat "$work/not-offered")"; failed=1; rm "$work/not-offered"; }; return $ended; } 2>/dev/null
# Without anyone it would restart as well, but only after five minutes.
restarts() { echo "$(did reboot) $(did "sleep 300")"; }
did() { grep -c -- "$1" "$work/did"; }
shown() { grep -cF -- "$1" "$work/pages"; }
kept() { (cd "$work/home/one" && cat "$@" 2>/dev/null | xargs); }

device; repair no-home fresh yes
is "fresh settings" "$(restarts) $(ls "$work"/home/one/.config/kwinrc "$work"/home/one/.config/crumpet-{home,phone}/tiles 2>/dev/null | wc -l)" "1 0 0"
is "  the old ones are kept" "$(kept "$work"/home/one/.before-repair/*/.config/{kwinrc,crumpet-home/tiles,crumpet-phone/tiles})" "x mine mine"
is "  it is the same home screen, and it locks as before" "$(kept .config/{crumpet-home/chosen,crumpet-phone/chosen,kscreenlockerrc})" "crumpet crumpet lock"
is "  what the children saved in games stays" "$(kept .local/share/crumpet-children/c1/.var/app/x/data/x .local/share/crumpet-home/x)" saved
is "  as the person" "$(stat -c %u "$work/home/one/.config/crumpet-home/chosen")" 1000
device; rm -r "$work/home/one/.config/crumpet-home"; ln -s "$work/data" "$work/home/one/.config/crumpet-home"; echo root > "$work/data/chosen"
repair no-home fresh yes; is "  also when it is a link, and what that leads to stays" "$(restarts) $(kept .config/crumpet-home/chosen) $(cat "$work/data/chosen") $([ -L "$work/home/one/.config/crumpet-home" ] || echo moved)" "1 0 root root moved"
device; repair no-home fresh cancel; is "  cancelled" "$(did reboot) $(did "sleep 300") $(kept .config/kwinrc)" "1 1 x"
device; rm -r "$work/home/one/.cache"; mkdir "$work/home/one/.cache" # which belongs to root
repair no-home fresh yes cancel; is "one that stops half way keeps them as well" "$(shown "could not be moved") $(kept .config/{crumpet-home/chosen,crumpet-phone/chosen,kscreenlockerrc})" "1 crumpet crumpet lock"
device; echo file > "$work/home/one/.before-repair"; repair no-home fresh yes cancel
is "when they cannot be moved, it says so" "$(shown "could not be moved") $(kept .config/kwinrc)" "1 x"

device; repair no-home; is "there is room" "$(shown "disk is full")" 0
echo 50 > "$work/free"; repair no-home room cancel
is "a full disk is told, also after it" "$(shown "disk is full") $(shown "too little room")" "2 1"
is "  what apps can get again goes, and nothing else" "$(cd "$work/home/one" && find . -type f -name x | sort | xargs)" "./.local/share/crumpet-children/c1/.var/app/x/data/x ./.local/share/crumpet-home/x ./.var/app/x/data/x ./Pictures/x"
rm "$work"/{did,pages}; echo 5000 > "$work/free"; echo 50 > "$work/before"; repair no-home room; is "  and with room again it restarts" "$(restarts) $(shown "too little room")" "1 0 0"; rm -f "$work/before"
device; mkdir "$work/data/theirs"; echo x > "$work/data/theirs/x"; chown -R 1000 "$work/data/theirs"; rm -r "$work/home/one/.cache"; ln -s "$work/data/theirs" "$work/home/one/.cache"
echo 50 > "$work/free"; repair no-home room cancel; is "  not through a link" "$(ls "$work/data/theirs")" x

device; repair no-home; is "without a screen it starts again after five minutes" "$(did "sleep 300") $(did reboot)" "1 1"
device; repair start; is "  before the home screen it goes on" "$? $(did reboot)" "1 0"
device; touch "$work/initrd"; echo '{"running":"1","previous":null,"went_back_from":"2"}' > "$work/status"; repair emergency
is "  and uses the other version when this one cannot be opened" "$(did "updater again changes") $(did reboot)" "1 1"
rm "$work"/{did,pages}; repair emergency left; is "with a screen that also happens by itself" "$(shown "countdown 60 left") $(shown "item left") $(did "updater again changes")" "1 1 1"
device; touch "$work/initrd"; echo '{"running":"1","previous":"0","went_back_from":null}' > "$work/status"; repair emergency back
is "  or the version before" "$(shown "countdown 60 back") $(shown "item back") $(did "updater rollback")" "1 1 1"

device; touch "$work/hangs"; repair no-home again; is "a disk that does not answer does not hold up a restart" "$(restarts)" "1 0"
kill "$(cat "$work/hanging")"

device; touch "$work/offline"; repair no-home newer cancel; is "without a network it says so" "$(shown "could not be reached") $(did "no-block crumpet-os-install")" "1 0"
device; repair no-home newer cancel; is "  and otherwise that there is nothing newer" "$(shown "There is no newer version to use")" 1

device; touch "$work/newer"; repair no-home newer; is "  and restarts with one" "$(restarts)" "1 0"; rm "$work/newer"
device; repair no-home off; is "turning off" "$(did poweroff)" 1
device; touch "$work/trial"; repair emergency; is "a version on trial goes back by itself, without a page" "$(ls "$work/pages" 2>/dev/null) $(did "sleep infinity")" " 1"; rm "$work/trial"

guarded() { device; echo ask > "$work/data/protection/mode"; echo "${1:-}" > "$work/status"; }
two='{"running":"1","previous":"0","went_back_from":null}'
guarded "$two"; repair no-home back "pin 1111" cancel; is "going back asks for the PIN" "$(shown "Enter the owner PIN") $(did "updater rollback")" "2 0"
guarded "$two"; repair no-home back "pin 2580"; is "  and works with it" "$(did "updater rollback") $(restarts)" "1 1 0"
guarded "$two"; touch "$work/initrd"; repair emergency back; is "  when this version cannot be opened it does not ask" "$(shown "Enter the owner PIN") $(did "updater rollback")" "0 1"
guarded; repair no-home erase yes "pin 1111" cancel; is "erasing asks for the PIN" "$(shown "Enter the owner PIN") $(did crumpet-os-reset)" "2 0"
guarded; repair no-home erase yes "pin 2580"; is "  and works with it" "$(did crumpet-os-reset)" 1
guarded; repair no-home forgot yes cancel; is "a forgotten PIN stays when the hour is cancelled" "$(shown "wait 3600") $(did "protect forget")" "1 0"
guarded; mkdir "$work/data/protection/needed-by"; echo x > "$work/data/protection/needed-by/family"
repair no-home erase yes forgot yes cancel; is "  with children too" "$(shown "wait 3600") $(did "protect forget") $(did crumpet-os-reset)" "1 0 0"
rm "$work/pages"; repair no-home erase yes forgot cancel; is "  also before it" "$(shown "wait 3600") $(did crumpet-os-reset)" "0 0"
rm "$work/pages"; repair no-home erase yes forgot yes go; is "  and after it everything is erased" "$(shown "wait 3600") $(did "protect forget") $(did crumpet-os-reset)" "1 0 1"
device; echo ask > "$work/data/protection/mode"; repair no-home forgot yes go cancel; is "a forgotten PIN" "$(shown "wait 3600") $(did "protect forget")" "1 1"
device; echo ask > "$work/data/protection/mode"; echo "populated 1" > "$work/cgroup/user.slice/cgroup.events"
repair no-home erase yes cancel; is "  not while a program of the person runs" "$(shown "Forgot the PIN") $(did "protect forget")" "0 0"
locked_desk() { device; echo "${1:-desk}" > "$work/lib/edition"; mkdir "$work/data/lock-screen"; echo "${2:-ask}" > "$work/data/lock-screen/mode"; }
locked_desk; repair no-home lock yes cancel; is "the lock screen's password stays when the hour is cancelled" "$(shown "wait 3600") $(did "protect forget")" "1 0"
locked_desk; repair no-home lock yes go cancel; is "a forgotten password of the lock screen" "$(shown "wait 3600") $(did "protect forget lock-screen$") $(did "protect forget$")" "1 1 0"
locked_desk phone; repair no-home off; is "  a phone does not offer it" "$(shown "Forgot the lock")" 0
locked_desk desk open; repair no-home off; is "  nor a desk without one" "$(shown "Forgot the lock")" 0
locked_desk; echo "populated 1" > "$work/cgroup/user.slice/cgroup.events"
repair no-home off; is "  nor while a program of the person runs" "$(shown "Forgot the lock")" 0
rm "$work/lib/edition"
is "  though it is told to end" "$(cat "$work/cgroup/user.slice/cgroup.kill")" 1
is "nobody can sign in meanwhile, but afterwards" "$(grep -oE "(un)?mask" "$work/did" | xargs)" "mask unmask"

device; touch "$work/no-data" "$work/locked"; repair no-home storage yes cancel
is "files that cannot be unlocked" "$(shown "could not be repaired") $(did "data open")" "1 1"
device; touch "$work/no-data"; mkdir -p "$work/run/try"; repair no-home storage yes; is "  or can again" "$(restarts)" "1 0"

device; repair no-home erase cancel; is "cancelling erases nothing" "$(did crumpet-os-reset)" 0

# What the counting of starts does when the repair screen is killed.
device; mkdir "$work/killed"; stub killed/repair <<< $'#!/bin/bash\nkill -9 $$'
sed "s,/usr/lib/crumpet-os,$work/killed,g; s,/var/lib/crumpet-os,$work/data,g" "$top/mkosi.extra/usr/lib/crumpet-os/starts" > "$work/killed/starts"
echo 3 > "$work/data/starts"; bash "$work/killed/starts" begin 2>/dev/null; is "people can sign in after a repair screen that was killed" "$? $(did unmask)" "0 1"

# Whether the home screen is up. A program with a /usr/bin of its own is not it.
mkdir "$work/usr"; cp "$(command -v bash)" "$work/usr/crumpet-home"; cp "$(command -v bash)" "$work/usr/other"
sed "s,/usr/bin,$work/usr,g; s/-u crumpet/-u 1000/" "$top/mkosi.extra/usr/lib/crumpet-os/home-is-up" > "$work/lib/home-is-up"
theirs=(setpriv --reuid=1000 --regid=1000 --clear-groups "$work/usr/crumpet-home" -c 'while :; do /usr/bin/sleep 0.2; done')
up() { # Whether it is, with what was just started
  local pid=$!; for _ in {1..100}; do [ "$(cat "/proc/$pid/comm")" = crumpet-home ] && break; /usr/bin/sleep 0.05; done
  [ "$(cat "/proc/$pid/comm" 2>/dev/null)" = crumpet-home ] || { echo "never started"; return; }
  timeout "$1" bash "$work/lib/home-is-up" > /dev/null && echo up || echo not; kill "$pid"; wait "$pid" 2>/dev/null
}
unshare -m /bin/sh -c '/usr/bin/mount --bind "$0/usr/other" "$0/usr/crumpet-home" && exec "$@"' "$work" "${theirs[@]}" & is "a program that only has its name is not the home screen" "$(up 1)" not
"${theirs[@]}" & is "  the real one is" "$(up 20)" up

[ $failed = 0 ] && echo "All as it should be." || echo "Something failed."
exit $failed
