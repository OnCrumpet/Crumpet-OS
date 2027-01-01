#!/bin/bash
# test-installer.sh
# Checks, in seconds and without a virtual machine, what the installer says about a disk and what it does to one.
# Runs as root, on loop devices: the scripts, sfdisk and systemd-repart are the real ones, only much smaller sizes.
# That what it makes starts is for "screens" and "beside" in test-sticks.sh.
set -uo pipefail
[ "$(id -u)" = 0 ] || { echo "This needs root, for loop devices."; exit 1; }
top=$(dirname "$(dirname "$(readlink -f "$0")")")
for one in sfdisk systemd-repart jq losetup mdir mkfs.vfat mkfs.ext4 mkfs.ntfs mkfs.btrfs cryptsetup ukify; do command -v $one > /dev/null || { echo "$one is missing."; exit 1; }; done
# Not in /tmp, which is in memory and can be too small for all the disks.
export WORK; WORK=$(mktemp -d "${TMPDIR:-/var/tmp}/crumpet-installer.XXXXXX")
loops=()
trap 'umount "$WORK"/run/* 2>/dev/null; losetup -d "${loops[@]}" 2>/dev/null; rm -rf "$WORK"' EXIT
mkdir "$WORK"/{bin,lib,run}
real_sfdisk=$(command -v sfdisk)
stub() { cat > "$WORK/bin/$1"; chmod +x "$WORK/bin/$1"; }
# What is named in "cut" ends everything there, like a plug that is pulled: "before WHAT" or "after WHAT".
for one in sfdisk systemd-repart bootctl; do
  run=$(command -v $one); [ $one != bootctl ] || run=true
  stub $one <<< "#!/bin/bash
echo \"$one \$*\" >> \"\$WORK/did\"
at() { [ ! -e \"\$WORK/cut\" ] || { read -r when what < \"\$WORK/cut\"; [[ \$when != \$1 || \"$one \$*\" != *\"\$what\"* ]] || { kill -9 -- -\$(cat \"\$WORK/pid\"); exit 9; }; }; }
at before \"\$@\"; $run \"\$@\"; ok=\$?; at after \"\$@\"; exit \$ok"
done
stub findmnt <<< $'#!/bin/bash\ncat "$WORK/root"'
stub lsblk <<< "#!/bin/bash
[ ! -e \"\$WORK/usb\" ] || [ \"\$*\" != \"-dno TRAN \$(cat \"\$WORK/usb\" 2>/dev/null)\" ] || { echo usb; exit; }
[ ! -e \"\$WORK/hidden\" ] || [[ \$* != *MOUNTPOINTS* ]] || exit 0
exec $(command -v lsblk) \"\$@\""
stub systemctl <<< $'#!/bin/bash\necho "$*" >> "$WORK/did"'
# A disk that keeps something else than it was given: "spoil" says which partition, and the word there that changes.
stub sync << 'S'
#!/bin/bash
if [ -e "$WORK/spoil" ]; then
  read -r part word < "$WORK/spoil"; rm "$WORK/spoil"
  at=33333333; [ -z "$word" ] || at=$(grep -obUam1 "$word" "$part" | cut -d: -f1)
  printf X | dd of="$part" bs=1 seek="$at" conv=notrunc status=none
fi
for dir in /usr/bin /bin; do [ ! -x $dir/sync ] || exec $dir/sync "$@"; done
S
echo $'IMAGE_VERSION=9' > "$WORK/os-release"
mkdir "$WORK/lib/install.d"
for plan in 00-esp 10-root; do sed 's/^\(Size.*=\).*/\164M/' "$top/mkosi.extra/usr/lib/crumpet-os/install.d/$plan.conf" > "$WORK/lib/install.d/$plan.conf"; done
cp -r "$top/mkosi.extra/usr/lib/crumpet-os/partitions" "$WORK/lib/"
sed -i 's/^\(SizeM.*=\)6G/\164M/; s/^SizeMinBytes=4G/SizeMinBytes=120M/' "$WORK"/lib/partitions/*/*.conf
sed -i "s,/run/crumpet-install,$WORK/run,; s/%A/9/" "$WORK"/lib/install.d/*
for script in installing installer data; do
  sed "s,/usr/lib/crumpet-os,$WORK/lib,g; s,/usr/lib/os-release,$WORK/os-release,; s,/run/crumpet-install,$WORK/run,
    s/== \"disk\" && \$1 !~ .zram|loop|ram./== \"loop\"/; s/echo 3 > .proc.sys.vm.drop_caches/true/
    s/1 << 30/1 << 20/; s/20 << 30/200 << 20/; s/32 << 30/300 << 20/; s/steady 3/steady 1/; s/1000000000/1000000/
    s,/run/crumpet-os,$WORK/crypt," "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$WORK/lib/$script"
done
# Only the disks of this test: whoever runs it may have others.
echo 'all_disks() { cat "$WORK/disks"; }' >> "$WORK/lib/installing"
chmod +x "$WORK/lib/data"
export PATH=$WORK/bin:$PATH

esp=C12A7328-F81F-11D2-BA4B-00A0C93EC93B root=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709
linux=0FC63DAF-8483-4772-8E79-3D69D8477DE4 windows=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7 reserved=E3C9E316-0B5C-4DB8-817D-F92DF00215AE
failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: \"$2\", not \"$3\""; failed=1; }; }
# disk SIZE [LINE...]: a new one, as $new, with these partitions as sfdisk takes them
disk() {
  local file; file=$(mktemp "$WORK/disk.XXXX"); truncate -s "$1" "$file"; shift
  [ $# = 0 ] || printf '%s\n' "$@" | $real_sfdisk -q "$file" || exit 1
  new=$(losetup --find --show --partscan "$file") || exit 1
  loops+=("$new"); udevadm settle 2>/dev/null
}
disk 300M "label: gpt" "size=80M, type=$esp" "size=64M, type=$root, name=crumpet-stick"; stick=$new
echo "${stick}p2" > "$WORK/root"
head -c 64M /dev/urandom > "${stick}p2"
mkfs.vfat "${stick}p1" > /dev/null; mkdir "$WORK/m"; mount "${stick}p1" "$WORK/m"
mkdir -p "$WORK/m/EFI/Linux" "$WORK/m/EFI/BOOT" "$WORK/m/loader/entries"
echo kernel > "$WORK/m/crumpet-stick.efi"; echo loader > "$WORK/m/EFI/BOOT/BOOTX64.EFI"; echo own > "$WORK/m/loader/loader.conf.own"
echo stick > "$WORK/m/loader/loader.conf"; echo x | tee "$WORK/m/loader/entries/crumpet-install.conf" > "$WORK/m/loader/entries/crumpet-try.conf"
echo "kernel=crumpet-os_9.efi" > "$WORK/m/crumpet-install.conf"; umount "$WORK/m"

ask() { setsid -w bash -c 'echo $$ > "$WORK/pid"; exec bash "$WORK/lib/installer"' <<< "$1" 2> "$WORK/err"; } 2>/dev/null
only() { printf '%s\n' "$@" > "$WORK/disks"; }
look() { ask '{"do": "look"}' | jq -c ".disks[] | select(.id == \"$1\")"; }
seen() { look "$1" | jq -r .seen; }
put() { # DISK HOW [SEEN] [MORE, as JSON]
  ask "$(jq -nc --arg d "$1" --arg h "$2" --arg s "${3:-$(seen "$1")}" '{do: "put", disk: $d, how: $h, seen: $s, language: "de", aloud: true} + $ARGS.positional[0]' --jsonargs "${4:-{\}}")" > "$WORK/said" 2>/dev/null
  tail -n 1 "$WORK/said" | jq -r 'if .done then "done" else .failed // "cut" end'
}
# After "cut": what was open then is not any more. What was killed can hold on to it for a moment.
plug_in() { # DISK
  local one; rm "$WORK/cut"
  for one in "$WORK"/{crypt,run}/*; do
    for _ in {1..100}; do mountpoint -q "$one" || break; umount "$one" 2>/dev/null || sleep .1; done
  done
  [ ! -e /dev/mapper/crumpet-installing ] || cryptsetup close crumpet-installing
  partx -u "$1"; udevadm settle
}
table() { $real_sfdisk --json "$1" | jq -c '.partitiontable.partitions[] | [.start, .size, .type, .uuid, .name]'; }
what() { look "$1" | jq -r '"\(.why)|\(.has | join(","))|\(.other)|\(.beside)|\([.parts[].what] | join(","))"'; }
# That everything a device needs is there, and nothing of the stick.
right() {
  local number name all=yes
  name=$($real_sfdisk --json "$1" | jq -r --arg t $root '.partitiontable.partitions[] | select(.type == $t and .name == "crumpet-os_9") | .node')
  [ -n "$name" ] && cmp -s "$name" "${stick}p2" || { echo "no system"; return; }
  number=$($real_sfdisk --json "$1" | jq -r --arg t $esp '[.partitiontable.partitions[] | select(.type == $t)][-1].node')
  partx -u "$1"; mount "$number" "$WORK/m" || { echo "no start files"; return; }
  (cd "$WORK/m" && find . -type f | LC_ALL=C sort | xargs; cat EFI/Linux/crumpet-os_9.efi loader/loader.conf crumpet-setup.conf) | xargs
  umount "$WORK/m"
}
all_there="./EFI/BOOT/BOOTX64.EFI ./EFI/Linux/crumpet-os_9.efi ./crumpet-setup.conf ./loader/loader.conf kernel own language=de aloud=yes"

# What the firmware would start by itself, in any partition it can read.
starts() { local part; for part in "$1"p*; do ! mdir -b -i "$part" ::/EFI/BOOT 2>/dev/null | grep -qi BOOTX64 || echo "$part"; done; }
disk 800M; empty=$new; only "$empty"
is "an empty disk" "$(what "$empty")" "||false|old|"
is "  gets the system" "$(put "$empty" whole)" done
is "  and all that it needs to start" "$(right "$empty")" "$all_there"
is "  where the firmware finds it" "$(starts "$empty")" "${empty}p1"
is "  which never goes backwards" "$(jq -s '[.[].percent // empty] | . == sort' "$WORK/said")" true
is "  and is then known" "$(what "$empty")" "|Crumpet OS|false|ours|start,Crumpet OS"
is "  and can be used once more, as a whole" "$(put "$empty" beside) $(put "$empty" whole)" "changed done"
disk 800M; only "$new"; echo "${new}p2" > "$WORK/spoil"
is "a disk that does not keep what was written is found out" "$(put "$new" whole)" bad
bad=$new; disk 800M; only "$bad" "$new"
is "  and another can be taken, or the same one again" "$(what "$new" | cut -d'|' -f1)$(what "$bad" | cut -d'|' -f1) $(put "$new" whole)" " done"
disk 800M; only "$new"; echo "${new}p1 kernel" > "$WORK/spoil"
is "the same with the start files" "$(put "$new" whole)" bad
is "  and it is not in use after that" "$(what "$new" | cut -d'|' -f1)" ""

both() { # A Windows disk with FREE room, and something on each partition
  disk "$1" "label: gpt" "size=40M, type=$esp, name=\"EFI system partition\"" "size=16M, type=$reserved" "size=200M, type=$windows, name=\"Basic data partition\"" "size=60M, type=$linux, name=other"
  mkfs.vfat "${new}p1" > /dev/null; mkfs.ntfs -qf "${new}p3" > /dev/null 2>&1; mkfs.ext4 -q "${new}p4"
  before=$(table "$new") bytes=$(cat "$new"p[1-4] | sha256sum)
}
kept() { is "  and nothing of the others changed" "$(table "$1" | head -n 4)$(cat "$1"p[1-4] | sha256sum)" "$before$bytes"; }
both 900M; only "$new"
is "Windows and Linux with room" "$(what "$new")" "|Windows,Linux|false||start,Windows,Windows,Linux"
is "  and how much" "$(($(look "$new" | jq .free) >> 20 > 570 && $(look "$new" | jq .free) >> 20 < 590))" 1
is "  get Crumpet OS beside them" "$(put "$new" beside)" done
is "  with all that it needs to start" "$(right "$new")" "$all_there"; kept "$new"
is "  and not twice" "$(put "$new" beside)" changed
both 500M; only "$new"
is "without enough room" "$(what "$new" | cut -d'|' -f4) $(put "$new" beside)" "room changed"; kept "$new"
both 900M; only "$new"; old=$(seen "$new"); $real_sfdisk -q --part-label "$new" 4 another; before=$(table "$new")
is "a disk that changed since it was shown is left alone" "$(put "$new" whole "$old")" changed; kept "$new"
is "so is one that is not in the list" "$(put "$stick" whole x)" changed

cut_off() { # WHERE DISK HOW
  echo "$1" > "$WORK/cut"; is "the power goes $1, $3" "$(put "$2" "$3")" cut
  # With the power, what is mounted is gone too.
  plug_in "$2"
}
disk 800M; other=$new
for cut in "before systemd-repart" "after systemd-repart" "before --wipe never"; do
  both 900M; only "$new"; cut_off "$cut" "$new" beside; kept "$new"
  # Most cuts come while it is being written, so that the rest is still missing.
  [ ! -b "${new}p6" ] || dd if=/dev/zero of="${new}p6" bs=1M seek=20 count=20 conv=notrunc status=none
  is "  what was half made does not count" "$(what "$new")" "|Windows,Linux|false||start,Windows,Windows,Linux"
  is "  and the next time it works" "$(put "$new" beside) $(table "$new" | wc -l) $(right "$new")" "done 6 $all_there"; kept "$new"
  disk 800M; only "$new" "$other"; cut_off "$cut" "$new" whole
  is "  nothing starts from it" "$(starts "$new")" ""
  is "  another disk can be taken then" "$(what "$other")" "||false|old|"
  is "  or the same one again" "$(put "$new" whole) $(right "$new")" "done $all_there"
done
for cut in "after --wipe never" "before bootctl" "after bootctl"; do
  both 900M; only "$new"; cut_off "$cut" "$new" beside; kept "$new"
  [ "$cut" = "after --wipe never" ] || is "  all that it needs to start is there" "$(right "$new")" "$all_there"
  is "  and it counts" "$(what "$new" | cut -d'|' -f2)" "Windows,Linux,Crumpet OS"
done

disk 800M "label: dos" "size=100M, type=7" "size=100M, type=83"; mkfs.ext4 -q "${new}p2"; only "$new"
is "the older kind of list" "$(what "$new")" "|Linux|false|old|other,Linux"
disk 800M; mkfs.ntfs -qfF "$new" > /dev/null 2>&1; only "$new"
is "files without a list of partitions are not nothing" "$(what "$new")" "||true|old|"
disk 800M; echo something | dd of="$new" bs=1M seek=2 status=none; only "$new"
is "nor is what nobody knows" "$(what "$new")" "||true|old|"
disk 800M "label: dos"; echo something | dd of="$new" bs=1M seek=2 status=none; only "$new"
is "nor is that behind an empty list" "$(what "$new")" "||true|old|"
both 900M; dd if=/dev/zero of="$new" bs=512 seek=1 count=1 status=none; udevadm settle; partx -d "$new" 2>/dev/null; udevadm settle; only "$new"
is "nor is a disk with a damaged list, which the kernel does not show" "$(what "$new")" "||true|unclear|"
both 900M; printf '\x07' | dd of="$new" bs=1 seek=466 status=none; only "$new"
is "nothing goes beside a Windows that starts by the older list" "$(what "$new" | cut -d'|' -f4) $(put "$new" beside)" "old changed"; kept "$new"
mirror() { printf 'Intel Raid ISM Cfg Sig. 1.0.00' | dd of="$1" bs=1 seek=$(($(blockdev --getsize64 "$1") - 1024)) conv=notrunc status=none; udevadm settle; }
disk 800M; other=$new; mirror "$other"; both 900M; mirror "$new"; only "$new" "$other"
is "one disk of a mirror" "$(what "$new" | cut -d'|' -f1) $(put "$new" beside) $(put "$new" whole)" "raid changed changed"; kept "$new"
only "$new"; is "  or with the marks of an old one" "$(what "$new" | cut -d'|' -f1,4) $(put "$new" beside)" "|raid changed"; kept "$new"
disk 800M; blockdev --setro "$new"; only "$new"; is "one that can only be read" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "locked changed"
blockdev --setrw "$new" # Or whoever gets this loop device next cannot write to it.
disk 800M; only "$new"; now=$(seen "$new"); is "two at once" "$(exec 8> "$WORK/run/lock"; flock 8; put "$new" whole "$now" 8>&-)" twice
disk 800M "label: gpt"; only "$new"; is "but a list with nothing in it is" "$(what "$new")" "||false||"
disk 100M; only "$new"; is "too small a disk" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "small changed"
both 900M; mount -o ro "${new}p4" "$WORK/m"; only "$new"; is "one in use" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "used changed"
touch "$WORK/hidden" # As when it runs from another Linux, in a folder of its own.
is "  also if what is mounted does not show" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "used changed"
id=$($real_sfdisk --part-uuid "$new" 4)
is "  nor can it be deleted then" "$(put "$new" beside "" "{\"remove\": [\"$id\"]}")" changed; rm "$WORK/hidden"; umount "$WORK/m"; kept "$new"
disk 800M; other=$new; disk 800M; mkfs.btrfs -q -d raid1 -m raid1 "$other" "$new"; mount "$other" "$WORK/m"; only "$other" "$new"
is "one of two disks that hold the same files" "$(what "$other" | cut -d'|' -f1) $(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "used used changed"; umount "$WORK/m"
disk 800M; only "$new" "$empty"; is "another disk has Crumpet OS" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "elsewhere changed"

# --- What is under "Advanced"

id_of() { $real_sfdisk --part-uuid "$1" "$2"; }
name_of() { $real_sfdisk --json "$1" | jq -r --arg n "$2" '.partitiontable.partitions[] | select(.name == $n) | .node'; }
both 500M; only "$new"; id=$(id_of "$new" 3) gone="{\"remove\": [\"$(id_of "$new" 3)\"]}"
sed -i 's/300 << 20/200 << 20/' "$WORK/lib/installer"
is "a partition that is to go counts as free" "$(ask "{\"do\": \"look\", \"remove\": [\"$id\"]}" | jq -r '.disks[0] | "\(.beside) \(.free > 200000000)"')" " true"
is "  but only when asked" "$(look "$new" | jq -r '"\(.beside) \([.parts[] | select(.files == "ntfs") | .uuid] | join(" "))"')" "room ${id,,}"
others=$(table "$new" | grep -vi "$id") bytes=$(cat "$new"p[124] | sha256sum)
mount "${new}p3" "$WORK/m" 2>/dev/null || mount -t ntfs3 "${new}p3" "$WORK/m"
is "  and not one in use" "$(put "$new" beside "" "$gone")" changed; umount "$WORK/m"
is "  then Crumpet OS takes its place" "$(put "$new" beside "" "$gone") $(right "$new")" "done $all_there"
is "  and nothing of the others changed" "$(table "$new" | grep -E 'EFI system|other|'$reserved)$(cat "$new"p[124] | sha256sum)" "$others$bytes"
both 500M; only "$new"
is "one that is not on that disk cannot go" "$(put "$new" beside "" "$gone")" changed; kept "$new"
sed -i 's/200 << 20/300 << 20/' "$WORK/lib/installer"

both 500M; only "$new"; sed -i 's/300 << 20/200 << 20/' "$WORK/lib/installer"
gone="{\"remove\": [\"$(id_of "$new" 3)\", \"$(id_of "$new" 4)\"]}" others=$(table "$new" | head -n 2)
echo "after --delete" > "$WORK/cut"
is "the power goes once two are deleted" "$(put "$new" beside "" "$gone")" cut; plug_in "$new"
is "  and only those are gone" "$(table "$new")" "$others"
is "  and the next time it works" "$(put "$new" beside) $(right "$new") $(table "$new" | head -n 2)" "done $all_there $others"

# Who deletes the system and keeps the files of before would start with those, and without the new passphrase.
disk 1500M "label: gpt" "size=64M, type=$root, name=crumpet-os_8" "size=64M, type=$root, name=_empty" "size=200M, name=crumpet-data"; only "$new"
gone="\"$(id_of "$new" 1)\", \"$(id_of "$new" 2)\"" all="\"$(id_of "$new" 3)\""
is "not beside files of an older Crumpet OS" "$(ask "{\"do\": \"look\", \"remove\": [$gone]}" | jq -r '.disks[0].beside') $(put "$new" beside "" "{\"remove\": [$gone], \"passphrase\": \"two words\"}")" "ours changed"
is "  but once they go too" "$(put "$new" beside "" "{\"remove\": [$gone, $all]}")" done
sed -i 's/200 << 20/300 << 20/' "$WORK/lib/installer"

# As from a system that runs on that disk.
both 900M; only "$new"; mount -o ro "${new}p4" "$WORK/m"
is "from the system that is there, beside it" "$(put "$new" beside)" done; umount "$WORK/m"
is "  with all that it needs to start" "$(right "$new")" "$all_there"; kept "$new"

disk 1500M; only "$new"
is "the partition for files can be smaller" "$(put "$new" whole "" '{"files": 300}')" done
is "  and the rest stays free" "$(table "$new" | jq -r '"\(.[4]) \(.[2] | ascii_downcase) \(.[1] * 512 / 1000000 | floor)"' | tail -n 2 | xargs)" \
  "_empty ${root,,} 67 crumpet-new 4d21b016-b534-45c2-a9fb-5c16e091fd2d 299"
is "  but not too small" "$(put "$new" whole "" '{"files": 7}') $(put "$new" whole "" '{"files": "1;x"}')" "what what"
both 900M; only "$new"; echo "after systemd-repart" > "$WORK/cut"
is "the power goes with all four half made" "$(put "$new" beside "" '{"files": 200}')" cut; plug_in "$new"
is "  and they are all made again" "$(what "$new" | cut -d'|' -f2) $(put "$new" beside "" '{"files": 200}') $(table "$new" | wc -l)" "Windows,Linux done 8"; kept "$new"

disk 1500M; only "$new"
is "with a passphrase" "$(put "$new" whole "" '{"passphrase": "two words %s\\"}') $(right "$new")" "done $all_there"
files=$(name_of "$new" crumpet-data)
opens() { printf %s "$1" | cryptsetup open --test-passphrase --key-file - "$files" 2>/dev/null && echo yes || echo no; }
is "  only that one opens the files" "$(opens 'two words %s\') $(opens crumpet) $(opens 'two words')" "yes no no"
is "  which the first start asks for" "$(cryptsetup luksDump "$files" | awk '/^Subsystem:/ {print $2}')" crumpet-asks
is "  both copies of the key are hard to guess" "$(cryptsetup luksDump "$files" | grep -c argon2id)" 2
is "  it is nowhere in the clear" "$(grep -c "two words" "$new" "$WORK/said" "$WORK/run/log" | cut -d: -f2 | xargs)" "0 0 0"
is "  nor still open" "$(ls /dev/mapper | grep -c crumpet)" 0
printf 'two words %%s\\' | cryptsetup open --key-file - "$files" crumpet-test && mount /dev/mapper/crumpet-test "$WORK/m"
is "  and the place for everyone's files is there" "$(ls "$WORK/m/home")" crumpet; umount "$WORK/m"; cryptsetup close crumpet-test
disk 1500M; only "$new"; echo "before --part-label" > "$WORK/cut"
is "the power goes before the files' place is ready" "$(put "$new" whole "" '{"passphrase": "two words"}') $(starts "$new")" "cut "; plug_in "$new"
is "  and the next time it works" "$(put "$new" whole "" '{"passphrase": "two words"}') $(right "$new")" "done $all_there"
is "one that no keyboard has at the start is refused" "$(put "$new" whole "" '{"passphrase": "größer"}') $(put "$new" whole "" '{"passphrase": "a\nb"}')" "what what"

disk 800M; only "$new"; : > "$WORK/did"
is "options for the kernel, and a start menu" "$(put "$new" whole "" '{"options": "mitigations=off a=\"b c\"", "menu": 5, "first": false}')" done
is "  which the page then tells" "$(tail -n 1 "$WORK/said" | jq -c .notes)" '["chosen"]'
is "  the firmware's list stays as it is" "$(grep -o "variables=[a-z]*" "$WORK/did")" variables=no
mount "${new}p1" "$WORK/m"
# Not to /dev/stdout: as root it puts a file in its place.
objcopy -O binary --only-section=.cmdline --set-section-flags .cmdline=alloc "$WORK"/m/loader/addons/*.addon.efi "$WORK/cmdline"
is "  the options come with every version" "$(tr -d '\0' < "$WORK/cmdline")" 'mitigations=off a="b c"'
is "  and the menu shows" "$(xargs < "$WORK/m/loader/loader.conf")" "own timeout 5"; umount "$WORK/m"
disk 800M; only "$new"; echo "$new" > "$WORK/usb"
is "a disk outside" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "outside changed"
is "  can be taken by who wants that" "$(ask '{"do": "look", "outside": true}' | jq -r .disks[0].why) $(put "$new" whole "" '{"outside": true}')" " done"; rm "$WORK/usb"

plan() { # It is still open from the time before, and only to be read.
  ! mountpoint -q "$WORK/run/stick" || umount "$WORK/run/stick"
  mount "${stick}p1" "$WORK/m"; printf %s "$1" > "$WORK/m/crumpet-plan.json"; umount "$WORK/m"; ask '{"do": "look"}' | jq -c .plan
}
is "what was chosen when the stick was made" "$(plan '{"format": 1, "language": "fr", "passphrase": "x"}')" '{"format":1,"language":"fr"}'
disk 800M; only "$new"; is "  does not come along to the device" "$(put "$new" whole) $(right "$new")" "done $all_there"
is "  nor does it matter if it is broken, or newer" "$(plan '{"format": 1') $(plan '{"format": 2}') $(plan '{"format": 1} {"format": 1}')" "null null null"

# What the first start takes over from the installer, from the start files to the settings.
takes() { # LINES [WHERE THE NEW FILE WOULD GO]
  local place; place=$(mktemp -d "$WORK/first.XXXX"); mkdir "$place/esp" "$place/var"
  printf '%s\n' "$1" > "$place/esp/crumpet-setup.conf"; [ -z "${2:-}" ] || ln -s "$2" "$place/var/from-installer.new"
  (bootctl() { echo "$place/esp"; }; eval "$(sed "s,/var/lib/crumpet-os,$place/var," "$top/mkosi.extra/usr/lib/crumpet-os/from-installer")") 2>/dev/null
  echo "$(cat "$place/var/from-installer" 2>/dev/null | xargs)|$(ls "$place/esp")"
}
is "the first start takes over the language, and nothing else" "$(takes $'language=de\naloud=yes\nother=1')" "language=de aloud=yes|"
is "  does without if there is none" "$(takes $'language=../x\nother=1')" "|"
is "  and leaves it for the next time if it cannot be kept" "$(takes language=de /dev/full)" "|crumpet-setup.conf"
is "  nor lost if there is no place for it" "$(takes language=de /nowhere/at/all)" "|crumpet-setup.conf"

[ $failed = 0 ] && echo "All as it should be." || { echo "Something failed."; cat "$WORK/err" "$WORK/run/log" 2>/dev/null | tail -n 20; }
exit $failed
