#!/bin/bash
# test-old-system.sh
# Checks, in a minute or two and without a virtual machine, how Crumpet OS takes over the files and the room of the
# system that it was installed from. Runs as root, on loop devices: the scripts, sfdisk, cryptsetup and Btrfs are the
# real ones, only the sizes are small, and what starts the services and keeps the firmware's list is made up.
set -uo pipefail
[ "$(id -u)" = 0 ] || { echo "This needs root, for loop devices."; exit 1; }
top=$(dirname "$(dirname "$(readlink -f "$0")")")
for one in sfdisk jq losetup mkfs.vfat mkfs.ext4 mkfs.btrfs cryptsetup setpriv; do command -v $one > /dev/null || { echo "$one is missing."; exit 1; }; done
export WORK; WORK=$(mktemp -d "${TMPDIR:-/var/tmp}/crumpet-old-system.XXXXXX") || exit 1
chmod 755 "$WORK"; mkdir "$WORK"/{bin,lib,run,var,boot,m}
disk=
off() { # As if the plug was pulled: nothing is open any more
  local one
  for one in "$WORK/var" "$WORK/boot" "$WORK/m" "$WORK"/run/old-system/*; do ! mountpoint -q "$one" || umount "$one" || umount -l "$one"; done
  for one in crumpet-place crumpet-data crumpet-before-0 crumpet-before-1; do [ ! -e "/dev/mapper/$one" ] || $real/cryptsetup close "$one"; done
  udevadm settle
  rm -rf "${WORK:?}/run"
}
trap 'off; [ -z "$disk" ] || losetup -d "$disk"; rm -rf "${WORK:?}"' EXIT
mkdir "$WORK/real"; real=$WORK/real
stub() { cat > "$WORK/bin/$1"; chmod +x "$WORK/bin/$1"; }
# What is named in "cut" ends everything there: "before WHAT" or "after WHAT".
for one in sfdisk btrfs cryptsetup dd; do
  ln -s "$(command -v $one)" "$real/$one"
  stub $one <<< "#!/bin/bash
echo \"$one \$*\" >> '$WORK/did'
at() { [ ! -e '$WORK/cut' ] || { read -r when what < '$WORK/cut'; now=\$1; shift; [[ \$when != \$now || \"$one \$*\" != *\"\$what\"* ]] || { mv '$WORK/cut' '$WORK/was-cut'; kill -9 -- -\$(cat '$WORK/pid'); exit 9; }; }; }
[[ ! -e '$WORK/no-table' || \"$one \$*\" != sfdisk*--wipe-partitions* ]] || exit 1
at before \"\$@\"; '$real/$one' \"\$@\"; ok=\$?; at after \"\$@\"; exit \$ok"
done
stub findmnt <<< "#!/bin/bash
case \$* in *PARTUUID*) lsblk -nro PARTUUID \$(cat '$WORK/disk')p5 ;; *) echo \$(cat '$WORK/disk')p6 ;; esac"
stub bootctl <<< "#!/bin/bash
echo '$WORK/boot'"
stub systemctl <<< "#!/bin/bash
[[ \$* != *is-failed* ]] || { [ -e '$WORK/stopped' ]; exit; }
echo \"systemctl \$*\" >> '$WORK/did'"
# A disk that cannot be told what is free, a kernel that does not let go, and a file that cannot be read.
stub blkdiscard <<< "#!/bin/bash
[ ! -e '$WORK/no-trim' ] && exec '$(command -v blkdiscard)' \"\$@\""
stub partx <<< "#!/bin/bash
[[ -e '$WORK/held' && \$* == *--delete* ]] && exit 1; exec '$(command -v partx)' \"\$@\""
stub tar <<< "#!/bin/bash
'$(command -v tar)' \"\$@\"; ok=\$?; [[ -e '$WORK/unreadable' && \$* == *--create* ]] && exit 2; exit \$ok"
# The other disks of this device. Those of whoever runs this are none of them.
stub lsblk <<< "#!/bin/bash
[[ \$* != *--json* ]] || { [ -e '$WORK/elsewhere' ] && cat '$WORK/elsewhere' || echo '{\"blockdevices\": []}'; exit; }
exec '$(command -v lsblk)' \"\$@\""
# Somebody at the device who knows what to type.
stub systemd-ask-password <<< "#!/bin/bash
cat '$WORK/passphrase'"
printf '#!/bin/bash\nexec bash "$WORK/lib/data" try < "$WORK/code"\n' > "$WORK/lib/ask-start-code"; chmod +x "$WORK/lib/ask-start-code"
for one in systemd-notify setfont; do stub $one <<< $'#!/bin/bash\nexit 0'; done; export CRUMPET_SCREEN=$WORK/screen
stub other-systems <<< "#!/bin/bash
echo \"other-systems \$*\" >> '$WORK/did'"
cp "$WORK/bin/other-systems" "$WORK/lib/"
printf '#!/bin/bash\necho home-is-up >> "$WORK/did"\n' > "$WORK/lib/home-is-up"; chmod +x "$WORK/lib/home-is-up"
for script in old-system running-linux data; do
  sed "s,/var/lib/crumpet-os,$WORK/var/lib,g; s,/usr/lib/crumpet-os,$WORK/lib,g; s,/run/crumpet-os,$WORK/run,g; s,/run/crumpet-install,$WORK/run,g
    s,\"/var\",\"$WORK/var\",g; s/1 << 20, 1 << 30/1 << 20, 1 << 22/; s/range(20)/range(2)/
    s,person = pwd.getpwuid(1000),person = pwd.struct_passwd((\"crumpet\"\, \"\"\, 1234\, 1234\, \"\"\, \"$WORK/var/home/crumpet\"\, \"\")),
    s/\"--init-groups\"/\"--clear-groups\"/" "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$WORK/lib/$script"
  chmod +x "$WORK/lib/$script"
done
export PATH=$WORK/bin:$PATH

failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: \"$2\", not \"$3\""; tail -n 5 "$WORK/log"; failed=1; }; }
esp=C12A7328-F81F-11D2-BA4B-00A0C93EC93B root=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 linux=0FC63DAF-8483-4772-8E79-3D69D8477DE4
var=4D21B016-B534-45C2-A9FB-5C16E091FD2D
apart() { setsid -w bash -c 'echo $$ > "$WORK/pid"; exec "$@"' - "$@" 2>> "$WORK/log"; } 2> /dev/null
ask() { apart "$WORK/lib/old-system" serve <<< "$1" > "$WORK/said"; tail -n 1 "$WORK/said"; }
data() { apart bash "$WORK/lib/data" "$@"; }
remove() { rm -f "${WORK:?}/run/old-system-why"; apart "$WORK/lib/old-system" remove; cat "$WORK/run/old-system-why" 2> /dev/null; }
go_on() { apart "$WORK/lib/old-system" go-on > /dev/null; }
sums() { (cd "$1" && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum); }
parts() { $real/sfdisk --json "$disk" | jq -r '[.partitiontable.partitions | sort_by(.start)[] | .name // "-"] | join(" ")'; }
start() { # As a device does it
  data open || return
  mount /dev/mapper/crumpet-data "$WORK/var" && mount "${disk}p5" "$WORK/boot"
}
# new [PASSPHRASE [other]]: the system of before with 1.5 GB, encrypted or not, and Crumpet OS behind it with 400 MB for files
new() {
  local on
  off; [ -z "$disk" ] || losetup -d "$disk"
  for on in file cut was-cut did log no-trim held unreadable elsewhere passphrase code stopped no-table; do rm -f "${WORK:?}/$on"; done
  truncate -s 2260M "$WORK/file"
  $real/sfdisk -q "$WORK/file" <<< "label: gpt
size=40M, type=$esp, name=\"EFI System Partition\"
size=60M, type=$linux
size=1400M, type=$linux
size=400M, type=$var, name=crumpet-new
size=40M, type=$esp
size=64M, type=$root, name=crumpet-os_9
size=64M, type=$root, name=_empty${2:+
size=40M, type=$linux, name=other}"
  disk=$(losetup --find --show --partscan "$WORK/file"); echo "$disk" > "$WORK/disk"; udevadm settle
  mkfs.vfat "${disk}p1" > /dev/null; if [ -n "${2:-}" ]; then mkswap -q "${disk}p2"; else mkfs.ext4 -q "${disk}p2"; fi; mount "${disk}p1" "$WORK/m"; mkdir -p "$WORK/m/EFI"/{BOOT,fedora}; umount "$WORK/m"; mkfs.vfat "${disk}p5" > /dev/null
  on=${disk}p3
  if [ -n "${1:-}" ]; then
    printf %s "$1" | $real/cryptsetup luksFormat -q --pbkdf pbkdf2 --pbkdf-force-iterations 1000 --key-file - "$on"
    printf %s "$1" | $real/cryptsetup open --key-file - "$on" crumpet-before-0; on=/dev/mapper/crumpet-before-0
  fi
  mkfs.btrfs -q "$on"; mount "$on" "$WORK/m"
  $real/btrfs -q subvolume create "$WORK/m/home"; $real/btrfs -q subvolume create "$WORK/m/root"
  mkdir -p "$WORK/m/home/lab"/{Pictures/Süden,.config,Videos} "$WORK/m/root/ostree/deploy/fedora/var/home"
  head -c 30M /dev/urandom > "$WORK/m/home/lab/Videos/a film.mkv"; head -c 3M /dev/urandom > "$WORK/m/home/lab/Pictures/Süden/1
2.jpg"
  echo "the old secret" > "$WORK/m/home/lab/.config/app"; echo root > "$WORK/m/root/secret"; ln -s "$WORK/m/root/secret" "$WORK/m/home/lab/link"
  $real/btrfs -q subvolume create "$WORK/m/home/lab/Own part"; echo inside > "$WORK/m/home/lab/Own part/file"
  echo mine > "$WORK/m/home/lab/-rf"; chmod 600 "$WORK/m/home/lab/-rf"; chown -Rh 1000:1000 "$WORK/m/home/lab"
  theirs=$(cd "$WORK/m/home/lab" && find . -path ./.config -prune -o -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum | sha256sum)
  umount "$WORK/m"; [ ! -e /dev/mapper/crumpet-before-0 ] || $real/cryptsetup close crumpet-before-0
  start || { echo "No files."; cat "$WORK/log"; exit 1; }
  mkdir -p "$WORK/var/lib" "$WORK/var/home/crumpet/Pictures"; chmod 755 "$WORK/var" "$WORK/var/home" "$WORK/var/lib"
  head -c 60M /dev/urandom > "$WORK/var/home/crumpet/Pictures/ours"; chown -R 1234:1234 "$WORK/var/home/crumpet"; sync
  ours=$(sums "$WORK/var/home")
  lsblk -nro PARTUUID "${disk}p"{1,2,3} | jq -Rnc --arg system "$(lsblk -nro PARTUUID "${disk}p3")" '{format: 1, name: "Fedora Linux 45 (Kinoite)", parts: [inputs], start: "fedora", system: $system}' > "$WORK/boot/crumpet-came-from.json"
}
# How many times that is anywhere on the disk.
on_disk() { python3 -c 'import mmap, sys; f = open(sys.argv[2], "rb"); m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ); at, n = m.find(sys.argv[1].encode()), 0
while at >= 0: at, n = m.find(sys.argv[1].encode(), at + 1), n + 1
print(n)' "$1" "$WORK/file"; }
again() { off; rm -f "$WORK/held"; partx --delete "$disk"; partx --add "$disk"; udevadm settle; start; }
same() { [ "$(sums "$WORK/var/home")" = "$ours" ] && $real/btrfs scrub start -B "$WORK/var" > /dev/null && echo yes || echo no; }
roomy() { echo $(($(df -B1 --output=size "$WORK/var" | tail -n 1) > 1850000000)); }
was_cut() { [ -e "$WORK/was-cut" ] && echo yes || echo no; rm -f "${WORK:?}/cut"; }
after="crumpet-data - crumpet-os_9 _empty" here="$WORK/var/home/crumpet/From Fedora Linux 45 (Kinoite)"

new
is "what it was installed from is known" "$(ask '{"do": "look"}' | jq -c '[.name, .state, .encrypted, .readable, .copied, .why, .gets > 1400e6]')" '["Fedora Linux 45 (Kinoite)","",false,true,false,"",true]'
is "  its files come over" "$(ask '{"do": "copy"}' | jq -c '[.done, .folder]')" '[true,"From Fedora Linux 45 (Kinoite)"]'
is "  all but the hidden ones" "$(sums "$here")" "$theirs"
is "  as the person's own" "$(find "$here" ! -uid 1234 -o ! -gid 1234 | wc -l)" 0
is "  which is remembered" "$(ask '{"do": "look"}' | jq .copied)" true
is "  a second time beside the first" "$(ask '{"do": "copy"}' | jq -r .folder)" "From Fedora Linux 45 (Kinoite) (2)"
is "  and nothing stays open" "$(mount | grep -c "$WORK/run")" 0
rm -rf "${WORK:?}/var/home/crumpet/From"*; ln -s "$WORK/boot" "$here (not finished)"
is "a link in its way leads nowhere" "$(ask '{"do": "copy"}' | jq .done) $(ls "$WORK/boot" | xargs) $(sums "$here")" "true crumpet-came-from.json $theirs"
rm -rf "${WORK:?}/var/home/crumpet/From"*
head -c 220M /dev/zero | tr '\0' x > "$WORK/var/full"; sync
is "files that do not fit are not begun" "$(ask '{"do": "copy"}' | jq -r .failed) $(ls "$WORK/var/home/crumpet")" "full Pictures"; rm -f "${WORK:?}/var/full"; sync

mount "${disk}p2" "$WORK/m"
is "what is there before it goes can be found" "$(($(on_disk "the old secret") > 0))" 1
is "its room is not taken while it is in use" "$(remove)" used; umount "$WORK/m"
exec 9> "$WORK/run/lock"; flock 9
is "nor during an update" "$(remove 9>&-)" busy; exec 9>&-
touch "$WORK/no-trim"; is "  but then it is" "$(remove) $(parts)" ' crumpet-moving crumpet-data - crumpet-os_9 _empty'
is "  and nobody can read it any more" "$(sync; on_disk "the old secret")" 0
is "  the firmware forgets it" "$(grep -c "other-systems forget .* .* " "$WORK/did")" 1
is "  and so do we" "$(ls "$WORK/boot")" ""
is "  while they move that is said" "$(data moving; ask '{"do": "look"}' | jq -r .state) $(touch "$WORK/stopped"; ask '{"do": "look"}' | jq -r .state)" "moving restart"
go_on; is "the files move" "$? $(parts) $(same)" "0 crumpet-moved crumpet-data - crumpet-os_9 _empty yes"
is "  once the home screen is there" "$(grep -o "^home-is-up\|^btrfs device [ar][a-z]*" "$WORK/did" | xargs)" "home-is-up btrfs device add btrfs device remove"
is "  what is left is a restart" "$(ask '{"do": "look"}' | jq -r .state)" restart
touch "$WORK/no-table"; for turn in first second; do
  is "  if both cannot be joined the files open all the same, the $turn time" "$(again; echo $?) $(parts) $(same)" "0 crumpet-moved crumpet-data - crumpet-os_9 _empty yes"
done; rm "$WORK/no-table"
is "  and that joins both" "$(again; echo $?) $(parts) $(same)" "0 $after yes"
go_on; is "  and uses it all" "$? $(roomy) $(same)" "0 1 yes"
is "  after which nothing is left to do" "$(ask '{"do": "look"}') $(go_on; echo $?)" "{} 0"

new oldwords
is "an encrypted one says so" "$(ask '{"do": "look"}' | jq -c '[.encrypted, .readable]')" '[true,true]'
is "  a wrong passphrase" "$(ask '{"do": "copy", "passphrase": "x"}' | jq -r .failed)" passphrase
is "  the right one" "$(ask '{"do": "copy", "passphrase": "oldwords"}' | jq -r .done) $(sums "$here")" "true $theirs"
is "  and it is closed again" "$(ls /dev/mapper | grep -c before)" 0
printf oldwords | $real/cryptsetup open --readonly --key-file - "${disk}p3" crumpet-before-0
is "  also if that was cut off the last time" "$(ask '{"do": "copy", "passphrase": "oldwords"}' | jq -r .done) $(ls /dev/mapper | grep -c before)" "true 0"
key=$($real/cryptsetup luksUUID "${disk}p3"); touch "$WORK/no-trim"
is "  without its keys nobody can read it" "$(remove; sync; on_disk "$key")" 0

new; mount "${disk}p3" "$WORK/m"; mkdir -p "$WORK/m/root/home/lab/Videos"; echo other > "$WORK/m/root/home/lab/Videos/a film.mkv"; chown -R 1000:1000 "$WORK/m/root/home/lab"; umount "$WORK/m"
touch "$WORK/unreadable"
is "what did not come over whole is taken away again" "$(ask '{"do": "copy"}' | jq -r .failed) $(ls "$WORK/var/home/crumpet") $(ask '{"do": "look"}' | jq .copied)" "copy Pictures false"; rm "$WORK/unreadable"
is "two homes of one name stay two" "$(ask '{"do": "copy"}' | jq .done) $(ls "$here" | xargs) $(find "$here" -name "a film.mkv" | wc -l)" "true lab lab (2) 2"

# Others on the disk. Its start files are at 1, and a swap at 2.
for shared in ubuntu Microsoft; do
  new; mount "${disk}p1" "$WORK/m"; mkdir "$WORK/m/EFI/$shared"; umount "$WORK/m"
  is "where $shared starts from too stays" "$(remove) $(parts)" " EFI System Partition crumpet-moving crumpet-data - crumpet-os_9 _empty"
done
new; dd if=/dev/zero of="${disk}p1" bs=1M count=1 conv=notrunc status=none
is "  as does what cannot be looked at" "$(remove) $(parts)" " EFI System Partition crumpet-moving crumpet-data - crumpet-os_9 _empty"
shared_ones() { dd if="$1" bs=1M status=none | sha256sum; }
new "" other; head -c 60M /dev/urandom > "${disk}p2"; head -c 40M /dev/urandom > "${disk}p8"; were=$(for part in 1 2 8; do shared_ones "${disk}p$part"; done); touch "$WORK/no-trim"
is "  and all but the system itself, if there is another Linux" "$(remove) $(parts)" " EFI System Partition - crumpet-moving crumpet-data - crumpet-os_9 _empty other"
is "  of which not a byte changes" "$([ "$(for part in 1 2 8; do shared_ones "${disk}p$part"; done)" = "$were" ] && echo same)" same
for one in '"/dev/sdx1", "pkname": "/dev/sdx", "type": "part", "fstype": "btrfs", "rm": false|EFI System Partition - ' '"/dev/sdx", "pkname": null, "type": "disk", "fstype": "LVM2_member", "rm": false|EFI System Partition - ' \
  '"/dev/sdx1", "pkname": "/dev/sdx", "type": "part", "fstype": "ntfs", "rm": false|' '"/dev/sdx1", "pkname": "/dev/sdx", "type": "part", "fstype": "ext4", "rm": true|'; do
  new; echo "{\"blockdevices\": [{\"partlabel\": null, \"name\": ${one%|*}}]}" > "$WORK/elsewhere"
  is "  nor if another disk has $(grep -o '"fstype.*' <<< "${one%|*}")" "$(remove) $(parts)" " ${one#*|}crumpet-moving crumpet-data - crumpet-os_9 _empty"
done

new; sed -i 's/"system":"[^"]*/"system":"/' "$WORK/boot/crumpet-came-from.json"
is "a system on another disk keeps what it has here" "$(ask '{"do": "look"}') $(remove)" "{} gone"

new; touch "$WORK/held"
is "the kernel does not let go" "$(remove) $(parts)" " $(echo crumpet-moving $after)"
is "  so nothing moves before a restart" "$(go_on; grep -c 'btrfs device add' "$WORK/did") $(ask '{"do": "look"}' | jq -r .state) $(same)" "0 restart yes"
go_on; again; go_on; again; go_on; is "  and then it comes to its end" "$(parts) $(roomy) $(same)" "$after 1 yes"

# Files with a passphrase from the installer, or a start code. Only whoever types it can open the new place.
for kind in passphrase code; do
  new; old=$disk"p4"; off; echo 1234567890 > "$WORK/$kind"
  for slot in 0 1; do $real/cryptsetup luksChangeKey -q --key-slot $slot --pbkdf pbkdf2 --pbkdf-force-iterations 1000 --key-file <(printf crumpet) "$old" <(printf 1234567890); done
  if [ $kind = code ]; then $real/cryptsetup token import --json-file - "$old" <<< '{"type": "crumpet-start-code", "keyslots": ["0", "1"], "code": ["0", "1"], "recovery": [], "language": "de"}'
  else $real/cryptsetup config "$old" --subsystem crumpet-asks; fi
  is "files with a $kind" "$(start; echo $?) $(same)" "0 yes"
  is "  do not move before it was typed again" "$(remove) $(go_on; grep -c 'btrfs device add' "$WORK/did") $(ask '{"do": "look"}' | jq -r .state)" " 0 restart"
  again; go_on; again; go_on
  is "  and then they do" "$(parts) $(roomy) $(same)" "$after 1 yes"
  is "  and nothing else opens them" "$(printf crumpet | $real/cryptsetup open --test-passphrase --key-file - "$($real/sfdisk --json "$disk" | jq -r '.partitiontable.partitions[] | select(.name == "crumpet-data").node')" 2> /dev/null; echo $?)" 2
done

# The power goes, and every time the person's own files have to be there, and it has to come to the same end.
for cut in "before sfdisk --quiet" "after sfdisk --quiet" "before cryptsetup luksHeaderRestore" "after cryptsetup luksHeaderRestore" \
  "before btrfs device add" "after btrfs device add" \
  "before btrfs device remove" "after btrfs device remove" "before sfdisk --no-reread" "after sfdisk --no-reread"; do
  new; echo "$cut" > "$WORK/cut"; remove > /dev/null; [ -e "$WORK/was-cut" ] || go_on
  is "the power goes $cut" "$(was_cut)" yes
  is "  and all files are there" "$(again; echo $?) $(same)" "0 yes"
  [ "$cut" != "before sfdisk --quiet" ] || is "  with the old system" "$(remove; parts | cut -d" " -f1)" crumpet-moving
  go_on; again; go_on; again; go_on
  is "  and it comes to its end" "$(parts) $(roomy) $(same)" "$after 1 yes"
done
for cut in "before dd" "after dd" "before sfdisk --quiet" "after sfdisk --quiet"; do
  new; remove; go_on; off; echo "$cut" > "$WORK/cut"; start
  is "the power goes $cut, when both are joined" "$(was_cut)" yes
  is "  and it comes to its end" "$(again; echo $?) $(parts) $(same)" "0 $after yes"
done

for cut in "before btrfs device remove" "after sfdisk --no-reread"; do
new; remove; key=$($real/cryptsetup luksUUID "${disk}p4"); echo "$cut" > "$WORK/cut"; go_on; off
both=$(on_disk "$key"); touch "$WORK/no-trim"
data forget; udevadm settle
is "erasing all when it was cut off $cut leaves one empty place" "$(was_cut) $(parts)" "yes crumpet-new - crumpet-os_9 _empty"
is "  and no key" "$((both > 2)) $(sync; on_disk "$key")" "1 0"
is "  that is made anew" "$(again; echo $?) $(ls "$WORK/var")" "0 home"
done

new; remove; go_on; touch "$WORK/no-table"
is "erasing that could not join both says so" "$(data forget; echo $?) $(parts)" "1 crumpet-moved crumpet-data - crumpet-os_9 _empty"; rm "$WORK/no-table"
$real/sfdisk --quiet --no-reread --no-tell-kernel --part-label "$disk" 4 crumpet-new; again; echo new > "$WORK/var/new"
is "  and whoever went on all the same keeps what is new" "$(again; echo $?) $(cat "$WORK/var/new")" "0 new"

[ $failed = 0 ] && echo "All as it should be." || { echo "Something failed."; tail -n 20 "$WORK/log"; }
exit $failed
