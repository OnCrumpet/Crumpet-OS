#!/bin/bash
# test-from-linux.sh
# Checks what install-from-linux.sh opens: the install- file of a release, or the Crumpet OS that is on the disk already, for
# whoever wants to have it once more or to take it away. The installer inside is a stand-in that says where it runs and
# ends as it is told. Runs as root, on loop devices. What the real one does then is in test-installer.sh.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
WORK=$(mktemp -d "${TMPDIR:-/var/tmp}/crumpet-from-linux.XXXXXX")
RUN=$(mktemp -d /run/crumpet-from-linux.XXXXXX) # What is in /run is seen from inside too.
new=
trap '[ -z "$new" ] || losetup -d "$new"; rm -rf "${WORK:?}" "${RUN:?}"' EXIT
failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: $2, not $3"; failed=1; }; }

# The stand-in for the installer.
inside() {
  local request n; read -r request
  [[ $request != *wait* ]] || { echo $$ > "$work/here"; for ((n = 0; n < 600; n++)); do [ ! -e "$work/go" ] || break; sleep .1; done; }
  [[ $request != *dies* ]] || exit 3
  cat /usr/lib/large > /dev/null && echo "$(cat /usr/lib/name) $request"
  [[ $request != *ends:* ]] || echo "{\"do\":\"back\",${request#*ends:}}" > "$work/now"
}
# system NAME: one that says its name, and waits before that if it is asked to
system() {
  local in=$WORK/$1 file
  mkdir -p "$in"/{dev,proc,sys,run,tmp,var,usr/lib/crumpet-os}
  for file in env bash cat sleep; do
    for file in "$(type -P "$file")" $(ldd "$(type -P "$file")" | grep -o '/[^ ]*'); do
      mkdir -p "$in$(dirname "$file")"; cp -Ln "$file" "$in$file"
    done
  done
  mkdir -p "$in/usr/bin"; cp -n "$(type -P env)" "$(type -P bash)" "$(type -P cat)" "$(type -P sleep)" "$in/usr/bin/" 2>/dev/null
  # Large and never the same, so that not all of it can be in memory already.
  head -c 20M /dev/urandom > "$in/usr/lib/large"; echo "$1" > "$in/usr/lib/name"
  cat > "$in/usr/lib/crumpet-os/installer" <<I
#!/usr/bin/bash
work=$RUN
$(declare -f inside)
inside
I
  chmod 755 "$in/usr/lib/crumpet-os/installer"
  mkfs.erofs --quiet "$in.erofs" "$in" > /dev/null
}
# disk LABEL=NAME...: a new one with these systems in it, as $new
disk() {
  local one number=0
  [ -z "$new" ] || losetup -d "$new"
  rm -f "$WORK/disk"; truncate -s 300M "$WORK/disk"
  { echo "label: gpt"; for one in "$@"; do echo "size=90M, name=\"${one%=*}\""; done; } | sfdisk -q "$WORK/disk"
  new=$(losetup -f --show -P "$WORK/disk"); udevadm settle
  for one in "$@"; do number=$((number + 1)); [ ! -e "$WORK/${one#*=}.erofs" ] || dd if="$WORK/${one#*=}.erofs" of="${new}p$number" bs=1M conv=notrunc status=none; done
  sync "$new"; udevadm settle
}
# The Linux that asks runs from that disk, or from "$from".
mkdir "$WORK/bin"; from=
# As on Fedora's Atomic Desktops: / is on no disk, and what lies under /sysroot is a folder in a Btrfs.
cat > "$WORK/bin/findmnt" <<'F'
#!/bin/bash
[ "${@: -1}" = /sysroot ] || { echo composefs; exit; }
[[ $1 == *v* ]] && echo "$CRUMPET_TEST_FROM" || echo "$CRUMPET_TEST_FROM[/root]"
F
chmod +x "$WORK/bin/findmnt"
sed "s,/run/crumpet-install,$RUN,g; s,/var/lib/crumpet-install,$WORK/kept,g" "$top/tools/install-from-linux.sh" > "$WORK/script"; chmod +x "$WORK/script"
run() { echo "$2" | CRUMPET_TEST_FROM=${from:-${new}p1} PATH=$WORK/bin:$PATH "$WORK/script" "$1" - 2> "$WORK/log"; }
# Nothing open any more. udev can still look at it for a moment.
closed() {
  local n
  for ((n = 0; n < 50; n++)); do
    # Without what comes before: once whoever mounted that is gone, the kernel does not tell it any more.
    losetup -nl -O BACK-FILE | grep -q "${WORK##*/}/\(file\|kept\)\|/${new##*/}p" || grep -q "$RUN/system" /proc/mounts || { echo yes; return; }
    sleep .2
  done; echo no
}
kept() { ls "$WORK/kept" 2> /dev/null | xargs; }
copying='{"at":"copying","percent":0}'
half=5b3f0e0c-7a0e-4f0b-9a55-1f6c3f1f2a02

system old; system newer; system stick
disk esp=none crumpet-stick=stick; cp "$WORK/disk" "$WORK/file"
is "the file of a release" "$(run "$WORK/file" look) $(closed)" "stick look yes"
is "a disk without Crumpet OS" "$(run "$new" '"look"') $(run "$new" '"next"')" '{"now":null,"disks":[]} {"failed":"changed","detail":"There is no Crumpet OS on this disk."}'
disk crumpet-os_20270101.9=old crumpet-os_20270101.10=newer
is "a disk with it: the newest one" "$(run "$new" look) $(closed)" "newer look yes"
from=/dev/null
is "  not if this Linux runs from another one" "$(run "$new" look; cat "$WORK/log")" "This Linux does not run from $new."
from=
is "  nor of a partition" "$(run "${new}p1" look)" ""
sfdisk -q --part-type "$new" 2 "$half" 2> /dev/null; udevadm settle
is "  nor one that was never finished" "$(run "$new" look)" "old look"
disk crumpet-os_20270101.9=old crumpet-os_20270101.10=none
is "  or the one before, if that cannot be opened" "$(run "$new" look) $(closed)" "old look yes"

# What "back" does: the partition goes while the installer is still at work.
disk crumpet-os_1=old; rm -f "$RUN/now"
run "$new" '"back" wait ends:"done":true,"notes":[]' > "$WORK/said" & here=$!
for ((n = 0; n < 300; n++)); do [ ! -e "$RUN/here" ] || break; sleep .1; done
is "taking it away begins with a copy" "$(ls "$RUN/here" | wc -l) $(kept) $(stat -c %a "$WORK/kept")" "1 system 700"
is "  who looks meanwhile is told" "$(run "$new" '"look"')" '{"now":{"do":"back","disk":"'"$new"'","at":"copying","percent":0,"going":true},"disks":[]}'
is "  nothing else begins" "$(run "$new" '"next"')" '{"failed":"twice","detail":""}'
is "  the partition is not needed any more" "$(partx --delete --nr 1 "$new" 2>&1)" ""
partx --add "$new"; dd if=/dev/urandom of="${new}p1" bs=1M count=60 status=none; sync; echo 3 > /proc/sys/vm/drop_caches; touch "$RUN/go"; wait "$here"
is "  and it goes on when that is overwritten" "$(cat "$WORK/said")" "$copying"$'\nold "back" wait ends:"done":true,"notes":[]'
is "  and nothing is left" "$(closed) $(kept)" "yes "
disk crumpet-os_1=old; run "$new" '"back" ends:"done":true,"notes":["again"]' > /dev/null
is "if it has to be asked again, the copy stays" "$(kept)" "system"
disk other=none
is "  and is used when Crumpet OS is gone" "$(run "$new" '"look"') / $(run "$new" '"back" ends:"done":true,"notes":[]' | tail -n 1)" 'old "look" / old "back" ends:"done":true,"notes":[]'
is "  and then goes" "$(closed) $(kept)" "yes "
is "  how it ended is still told" "$(run "$new" '"look"')" '{"now":{"do":"back","done":true,"notes":[],"going":false},"disks":[]}'
is "  also while something goes on" "$(exec 8> "$RUN/lock"; flock 8; run "$new" '"look"' 8>&-)" '{"now":{"do":"back","done":true,"notes":[],"going":true},"disks":[]}'
disk crumpet-os_1=old; cat > "$WORK/bin/df" <<< $'#!/bin/bash\necho 1000'; chmod +x "$WORK/bin/df"
is "without room for the copy" "$(run "$new" '"back"'; cat "$RUN/now"; kept)" "$copying"$'\n{"failed":"room","detail":"There is not enough room in '"$WORK/kept"$'."}\n{"do":"back","disk":"'"$new"'","failed":"room","detail":"There is not enough room in '"$WORK/kept"'."}'
rm "$WORK/bin/df"
rm -f "$RUN"/{here,go}; run "$new" '"look" wait' > /dev/null & here=$!
for ((n = 0; n < 300; n++)); do [ ! -e "$RUN/here" ] || break; sleep .1; done
is "two can look at the same time" "$(run "$new" '"look"')" 'old "look"'
run "$new" '"back" ends:"done":true,"notes":[]' > "$WORK/said" & other=$!
for ((n = 0; n < 100; n++)); do ! grep -q -- "->.*:$(stat -c %i "$RUN/disk.lock") " /proc/locks || break; sleep .1; done
is "  and \"back\" waits for them" "$([ $n -lt 100 ] && echo waits)$(cat "$WORK/said")" waits
is "  but nobody opens the lock who could hold it for ever" "$(stat -c %a "$RUN/disk.lock")" 600
pkill -9 -P "$here" -f "$WORK/script"; kill -9 "$(cat "$RUN/here")"; wait "$here" 2> /dev/null
is "  and nothing stays open if that is ended by force" "$(closed)" yes
wait "$other"; is "  but not for ever" "$(tail -n 1 "$WORK/said")" 'old "back" ends:"done":true,"notes":[]'
disk crumpet-os_1=old; rm -f "$RUN/now"; echo '"back"' > "$WORK/asks"
CRUMPET_TEST_FROM=${new}p1 PATH=$WORK/bin:$PATH "$WORK/script" "$new" - < "$WORK/asks" 2> /dev/null | head -c 1 > /dev/null
is "it goes on when nobody listens any more" "$(kept) $(cat "$RUN/now")" 'system {"do":"back","disk":"'"$new"'","at":"copying","percent":0}'
echo broken > "$WORK/bin/losetup"; chmod +x "$WORK/bin/losetup"
is "what goes wrong after the copy is said too" "$(run "$new" '"back"' | tail -n 1)" '{"failed":"write","detail":"It could not be opened."}'; rm "$WORK/bin/losetup"
echo '{"do":"back","done":true,"notes":[]}' > "$RUN/now"; run "$new" look > /dev/null
is "a copy that was left behind goes with the next look" "$(closed) $(kept)" "yes "
run "$new" '"back" dies' > /dev/null
is "if it ends without a word, that is told" "$(run "$new" '"look" dies'; cat "$RUN/now")" '{"do":"back","disk":"'"$new"'","failed":"write","detail":"It ended too early."}'
is "anything else gets the help" "$("$top/tools/install-from-linux.sh" /nothing | head -1)" "install-from-linux.sh FILE|DISK [-]"
[ $failed = 0 ] && echo "All as it should be."
exit $failed
