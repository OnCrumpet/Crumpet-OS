#!/bin/bash
# test-data.sh
# Checks how the encrypted partition is made, opened and erased, in seconds and without a virtual machine.
# The script is the real one, and so are the disk's partitions, in files. What encrypts and mounts is made up,
# but for the part about bad spots: there the real cryptsetup makes the keys and tries them.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
export WORK=$work CRUMPET_SCREEN=$work/screen; mkdir "$work"/{bin,mapper,run,sys}
sfdisk=$(PATH=$PATH:/usr/sbin command -v sfdisk) dd=$(command -v dd)
crypt=$(PATH=$PATH:/usr/sbin command -v cryptsetup) || { echo "cryptsetup is missing."; exit 1; }
stub() { cat > "$work/bin/$1"; chmod +x "$work/bin/$1"; }
# What is named in "cut" ends the script there, like a plug that is pulled. What is in "fails" only fails.
says=$'#!/bin/bash
line=" ${0##*/} $* "; echo "$line" >> "$WORK/did"
is_in() { [ -e "$WORK/$1" ] && while IFS= read -r what; do [[ $line != *$what* ]] || return 0; done < "$WORK/$1"; return 1; }
! is_in cut || { kill -9 $PPID; exit 9; }
! is_in fails || exit 1
'
stub cryptsetup <<< "$says crypt=$crypt"'
if [ -e "$WORK/real" ] && [ $1 != close ]; then
  # On the disk itself it gives up at a bad spot. Opening is only tried, as nothing is mounted here.
  [[ $1 != @(open|luksDump) || ! -s $WORK/bad || $line == *" --header "* || $line == *" luksDump "*"$WORK/run/header "* ]] || exit 1
  args=(); for arg; do case $arg in crumpet-data | crumpet-installing | --allow-discards | --persistent) ;; *) args+=("$arg") ;; esac; done
  [ $1 != open ] || args+=(--test-passphrase)
  "$crypt" "${args[@]}" || exit
fi
case $1 in open) touch "$WORK/mapper/${!#}" ;; close) rm "$WORK/mapper/${!#}" ;; esac'
for one in mkfs.btrfs mount umount btrfs systemctl systemd-notify setfont; do stub $one <<< "$says"; done
stub sfdisk <<< "$says exec $sfdisk \"\$@\""
# Spots in "bad", in pieces of 4 KB, cannot be read. It stops there, or goes on with nothing in their place.
stub dd <<< "$says dd=$dd"'
[[ -s $WORK/bad && $line == *" if=$WORK/disk2 "* ]] || exec "$dd" "$@"
cp "$WORK/disk2" "$WORK/seen"
while read -r at; do
  if [[ $line == *" conv=noerror,sync "* ]]; then "$dd" if=/dev/zero of="$WORK/seen" bs=4K seek="$at" count=1 conv=notrunc status=none
  else truncate -s $((at * 4096)) "$WORK/seen"; fi
done < "$WORK/bad"
"$dd" "${@/#if=*/if=$WORK/seen}"; exit 1'
# Who sits at the keyboard types the lines of "typed", and goes away after them.
stub systemd-ask-password <<< "$says"'
IFS= read -r line < "$WORK/typed" || exit 1; sed -i 1d "$WORK/typed"; printf "%s\n" "$line"'
stub mountpoint <<< $'#!/bin/bash\n[ -e "$WORK/mounted" ]'
stub findmnt <<< $'#!/bin/bash\necho "$WORK/disk1"'
stub lsblk <<< $'#!/bin/bash\necho disk'
sed "s,/dev/mapper,$work/mapper,g; s,/run/crumpet-os,$work/run,g; s,/proc/cpuinfo,$work/cpuinfo,g; s,/sys/class/block,$work/sys,
     s,disk=/dev/,disk=$work/,; s,\[ \(! \)\?-b ,[ \1-f ,; s/ [io]flag=direct//" "$top/mkosi.extra/usr/lib/crumpet-os/data" > "$work/data"
export PATH=$work/bin:$PATH
aes() { echo "flags : fpu vaes $1 sse" > "$work/cpuinfo"; }; aes aes

failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: $2, not $3"; failed=1; }; }
disk() { # NAME: a disk with a partition called that, between two others, all full of something
  local n; rm -f "$work"/disk*; truncate -s 80M "$work/disk"
  printf 'label: gpt\nsize=20MiB,name=crumpet-os_1\nsize=30MiB,name=%s\nsize=20MiB,name=other\n' "$1" | $sfdisk -q "$work/disk"
  for n in 1 2 3; do head -c 20M /dev/zero | tr '\0' x > "$work/disk$n"; mkdir -p "$work/sys/disk$n"; echo $n > "$work/sys/disk$n/partition"; done
  start
}
start() { rm -f "$work"/{did,cut,fails} "$work"/mapper/*; touch "$work/did"; }
data() { bash "$work/data" "$@" 2> "$work/log"; } 2>/dev/null
label() { $sfdisk --part-label "$work/disk" 2; }
did() { grep -cF -- "$1" "$work/did"; }

for step in "cryptsetup luksFormat" "cryptsetup luksAddKey" "cryptsetup open" mkfs.btrfs " mount" "btrfs --quiet subvolume" umount --part-label; do
  for how in cut fails; do
    disk crumpet-new; echo "$step" > "$work/$how"; data open 2>/dev/null; worked=$?
    is "$how at $step: it is not finished" "$([ $worked = 0 ] && echo done) $(label)" " crumpet-new"
    [ $how = cut ] || is "  and not open" "$(ls "$work/mapper")" ""
    start; data open; is "  and is made again at the next start" "$? $(did luksFormat) $(label)" "0 1 crumpet-data"
  done
done
start; data open; is "a finished one is only opened" "$? $(did luksFormat) $(did mkfs) $(did "cryptsetup open")" "0 0 0 1"
start; echo "cryptsetup open" > "$work/fails"; data open; is "a damaged one is never made again" "$? $(did luksFormat) $(did mkfs) $(label)" "1 0 0 crumpet-data"
start; printf '%s\n' "--key-file - $work" "--key-slot 0" > "$work/fails"; data open; is "it goes on to the second copy of the key" "$? $(did "--header")" "0 0"
start; touch "$work/mapper/crumpet-data"; data open; is "one that is open already is left as it is" "$? $(did cryptsetup)" "0 0"
disk crumpet-new; touch "$work/mapper/crumpet-data" "$work/mounted"; data open; rm "$work/mounted"
is "one that was stopped half made is closed and made again" "$? $(grep -oE "umount|cryptsetup (close|luksFormat)" "$work/did" | head -3 | paste -sd,) $(label)" "0 umount,cryptsetup close,cryptsetup luksFormat crumpet-data"

touch "$work/real"; disk crumpet-new; data open; is "the real cryptsetup makes one" "$? $("$crypt" luksDump "$work/disk2" | grep -c ': luks2$')" "0 2"
is "  whose disk may know what is empty, also later" "$(did "open --allow-discards --persistent")" 1
start; data open; is "  and it opens" "$? $(did "--key-slot")" "0 0"
# Both copies of what describes the keys, at 0 and 16 KB, and the two keys, from 32 KB and from 284 KB on.
for bad in 0 1 4 5 8 9 70 71 72 "0 9" "4 72" "0 71"; do
  tr ' ' '\n' <<< "$bad" > "$work/bad"; start; data open
  is "with a bad spot at $bad it still opens" "$? $(did "--header") $(ls "$work/run/header" 2>/dev/null)" "0 $([[ " $bad " =~ \ (8|9|70)\  ]] && echo 2 || echo 1) "
done
printf '%s\n' 0 4 > "$work/bad"; start; data open; is "without any description it does not, and is left alone" "$? $(did luksFormat) $(label)" "1 0 crumpet-data"
rm "$work/bad"
start; data open; is "without a passphrase of their own, nobody is asked" "$? $(did ask-password) $(did deadline)" "0 0 0"

# With a passphrase, as the installer makes it.
typed() { start; printf '%s\n' "$@" > "$work/typed"; }
disk crumpet-new; data make "$work/disk2" <<< ""; is "no passphrase is not one" "$? $(did luksFormat) $(label)" "2 0 crumpet-new"
data make "$work/disk2" <<< "a good long one"; is "the installer makes one with a passphrase" "$? $(label) $(ls "$work/mapper")" "0 crumpet-data "
is "  which is slow to guess" "$("$crypt" luksDump "$work/disk2" | grep -c argon2id)" 2
is "  and what opens all others does not open it" "$(printf crumpet | "$crypt" open --test-passphrase --key-file - "$work/disk2" 2> /dev/null; echo $?)" 2
typed "a good long one"; data open; is "it is asked for at the start" "$? $(did ask-password) $(ls "$work/mapper")" "0 1 crumpet-data"
is "  and nobody who is slow to type is taken for a start that is stuck" "$(ls "$work/run" | grep -cx asked) $(did "start --no-block crumpet-os-deadline-unlocked.timer")" "1 1"
units=$top/mkosi.extra/usr/lib/systemd/system; unit() { sed -n "s/^$2=//p" "$units/$1"; }
is "  nor does turning off or erasing wait for what nobody types" "$(unit crumpet-os-data.service Conflicts)" shutdown.target
is "  by the units themselves" "$(unit crumpet-os-deadline.timer Unit) $(unit crumpet-os-deadline.service ConditionPathExists) $(unit crumpet-os-deadline-unlocked.timer Unit) $(unit 'dev-mapper-crumpet\x2ddata.device.d/10-crumpet.conf' After)" "crumpet-os-deadline.service !/run/crumpet-os/asked crumpet-os-give-up.service crumpet-os-data.service"
typed "a good long one"; echo setfont > "$work/fails"; data open
is "letters that stay small do not keep anybody out" "$? $(did ask-password) $(did setfont)" "0 1 26"; rm "$work/fails"
typed wrong crumpet "a good long one"; data open
is "a wrong one is asked for again" "$? $(did ask-password) $(did "That was not it") $(ls "$work/mapper")" "0 3 2 crumpet-data"
typed wrong; data open; is "without the right one it stays closed" "$? $(ls "$work/mapper") $(did luksFormat) $(label)" "1  0 crumpet-data"
for bad in 0 4 8; do
  echo $bad > "$work/bad"; typed "a good long one"; data open
  is "with a bad spot at $bad it is still asked for" "$? $(did ask-password) $(ls "$work/mapper")" "0 1 crumpet-data"
done
rm "$work"/{bad,real}
disk crumpet-new; data open; is "with AES" "$(did aes-xts) $(did adiantum)" "1 0"
aes ""; disk crumpet-new; data open; is "without AES" "$(did aes-xts) $(did adiantum)" "0 1"

for name in crumpet-data crumpet-new; do
  disk $name; is "there is something to erase" "$(head -c 16M "$work/disk2" | tr -d x | wc -c)" 0
  data forget; is "  nothing is left of the key in $name" "$(head -c 16M "$work/disk2" | tr -d '\0' | wc -c)" 0
  is "  and that is written before it goes on" "$(did "conv=fsync")" 1
  is "  and nothing else is touched" "$(cat "$work"/disk[13] <(tail -c +$((16 * 1048576 + 1)) "$work/disk2") | tr -d x | wc -c)" 0
done
disk crumpet-data; printf '%s\n' "bs=1M" "seek=9 " > "$work/fails"; data forget
is "all but a bad spot is destroyed" "$(head -c 16M "$work/disk2" | tr -d '\0' | wc -c) $(grep -c "could not be destroyed" "$work/log")" "4096 1"

[ $failed = 0 ] && echo "All as it should be." || echo "Something failed."
exit $failed
