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
mkdir "$WORK"/{bin,lib,run,vars}
real_sfdisk=$(command -v sfdisk)
stub() { cat > "$WORK/bin/$1"; chmod +x "$WORK/bin/$1"; }
# What is named in "cut" ends everything there, like a plug that is pulled: "before WHAT" or "after WHAT".
for one in sfdisk systemd-repart bootctl btrfs; do
  run=$(command -v $one); [ $one != bootctl ] || run=$WORK/lib/bootctl
  stub $one <<< "#!/bin/bash
echo \"$one \$*\" >> \"\$WORK/did\"
at() { [ ! -e \"\$WORK/cut\" ] || { read -r when what < \"\$WORK/cut\"; [[ \$when != \$1 || \"$one \$*\" != *\"\$what\"* ]] || { kill -9 -- -\$(cat \"\$WORK/pid\"); exit 9; }; }; }
at before \"\$@\"; $run \"\$@\"; ok=\$?; at after \"\$@\"; exit \$ok"
done
echo uninitialized > "$WORK/machine-id" # As it is in the system that is put there
# What bootctl does with the firmware's list: an entry for the partition that is mounted there, and first.
cat > "$WORK/lib/bootctl" << 'P'
#!/usr/bin/python3
import os, struct, subprocess, sys, uuid
if not len(open(os.environ["WORK"] + "/machine-id").read().strip()) == 32:
    sys.exit("No machine ID set.")
given = dict(a[2:].split("=", 1) for a in sys.argv[1:] if "=" in a)
if given.get("variables") == "yes":
    vars, of = os.environ["WORK"] + "/vars", "-8be4df61-93ca-11d2-aa0d-00e098032b8c"
    # The findmnt of this test only knows the stick.
    node = next(line.split()[0] for line in open("/proc/mounts") if line.split()[1] == given["esp-path"])
    part = uuid.UUID(subprocess.check_output(["lsblk", "-dnro", "PARTUUID", node], text=True).strip())
    # It makes two, and both come before all others.
    added = []
    for name, file in (("Linux Boot Manager", "systemd-bootx64"), ("Fallback Linux Boot Manager", "systemd-boot-fallbackx64"))[:1 if "--only-one" in sys.argv else 2]:
        path = f"\\EFI\\systemd\\{file}.efi\0".encode("utf-16-le")
        drive = struct.pack("<BBHIQQ16sBB", 4, 1, 42, 1, 0, 0, part.bytes_le, 2, 2) + struct.pack("<BBH", 4, 4, 4 + len(path)) + path + b"\x7f\xff\4\0"
        number = next(n for n in range(99) if not os.path.exists(f"{vars}/Boot{n:04X}{of}"))
        open(f"{vars}/Boot{number:04X}{of}", "wb").write(b"\7\0\0\0" + struct.pack("<IH", 1, len(drive)) + f"{name}\0".encode("utf-16-le") + drive)
        added.append(struct.pack("<H", number))
    order = open(f"{vars}/BootOrder{of}", "rb").read()[4:] if os.path.exists(f"{vars}/BootOrder{of}") else b""
    open(f"{vars}/BootOrder{of}", "wb").write(b"\7\0\0\0" + b"".join(reversed(added)) + order)
P
chmod +x "$WORK/lib/bootctl"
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
for script in installing installer data running-linux other-systems; do
  sed "s,/usr/lib/crumpet-os,$WORK/lib,g; s,/usr/lib/os-release,$WORK/os-release,; s,/run/crumpet-install,$WORK/run,
    s/== \"disk\" && \$1 !~ .zram|loop|ram./== \"loop\"/; s/echo 3 > .proc.sys.vm.drop_caches/true/
    s/1 << 30/1 << 20/; s/20 << 30/200 << 20/; s/32 << 30/300 << 20/; s/steady 3/steady 1/; s/1000000000/1000000/
    s/32 \* GIB, 10 \* GIB/300 * MIB, 50 * MIB/; s,/sys/firmware/efi/efivars,$WORK/vars,
    s,/etc/machine-id,$WORK/machine-id,; s,/run/crumpet-os,$WORK/crypt,; s,\"LC_ALL\": \"C\"},\"LC_ALL\": \"C\"\, \"WORK\": \"$WORK\"},; s,^\(PLACES\|TOP\) = .*,\1 = {\"$WORK/m\"},; s,^START = .*,START = {\"$WORK/start\"}," "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$WORK/lib/$script"
done
# Only the disks of this test: whoever runs it may have others.
echo 'all_disks() { cat "$WORK/disks"; }' >> "$WORK/lib/installing"
chmod +x "$WORK"/lib/{data,running-linux,other-systems}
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
  local one; rm "$WORK/cut"; ! mountpoint -q "$WORK/machine-id" || umount "$WORK/machine-id"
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
came() { echo "${all_there/.\/crumpet-setup.conf/./crumpet-came-from.json ${1:+$1 }./crumpet-setup.conf}"; } # From a Linux that is running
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
# For a program that was closed meanwhile.
how_far() { ask '{"do": "look"}' | jq -c ".now | ${1:-.}"; }
rm -f "$WORK/run/now"; is "nothing was asked yet" "$(how_far)" null
echo "after systemd-repart" > "$WORK/cut"; put "$new" whole > /dev/null
is "what was ended by force" "$(how_far '[.do, .disk == "'"$new"'", .going, .at != null, .done, .failed]')" '["put",true,false,true,null,null]'; plug_in "$new"
is "  while it goes on that is said" "$(exec 8> "$WORK/run/lock"; flock 8; how_far .going 8>&-; put "$new" whole "$now" 8>&-; how_far .failed 8>&-)" "true
twice
null"
put "$new" whole > /dev/null; is "  and how it ended" "$(how_far '[.going, .done, .notes, .at, .percent]')" '[false,true,[],null,null]'
put "$new" whole wrong > /dev/null; is "  or why it did not work" "$(how_far '[.done, .failed]')" '[null,"changed"]'
echo "after systemd-repart" > "$WORK/cut"; put "$new" whole "" '{"passphrase": "two words"}' > /dev/null
is "  everyone may read it, and no passphrase is in it" "$(stat -c %a "$WORK/run/now"; grep -c "two words" "$WORK/run/now"; how_far .going; stat -c %a "$WORK/run/lock")" "644
0
false
600"; plug_in "$new"
is "  two who look do not take each other for it" "$(exec 8< "$WORK/run/lock"; flock -s 8; how_far .going 8>&-)" false
cp "$WORK/lib/installer" "$WORK/whole"
# Only the installer itself is ended, and not what it started.
disk 800M; only "$new"; sed -i '/^watch() {/a\  kill -9 $$' "$WORK/lib/installer"; put "$new" whole > /dev/null; cp "$WORK/whole" "$WORK/lib/installer"
for ((n = 0; n < 50; n++)); do [ "$(how_far .going)" = true ] || break; sleep .2; done
is "nobody holds the lock on when only the installer is ended" "$(how_far '[.going, .done]')" '[false,null]'; : > "$WORK/cut"; plug_in "$new"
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
is "  with all that it needs to start" "$(right "$new")" "$(came)"; kept "$new"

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

# --- From a Linux that is running there, which is made smaller first

vars=$WORK/vars of=-8be4df61-93ca-11d2-aa0d-00e098032b8c
# The disk as BEFORE, the Linux with 900 MB, and BEHIND, as sfdisk takes them. Its files are mounted at m, as process 1
# sees it too, and that is its "/".
linux_at=99
linux_runs() { # With $linux_size instead of 900 MB, if that is set. SIZE OF THE DISK [PASSPHRASE [BEFORE [BEHIND]]]
  local n file
  rm -f "${vars:?}"/*
  # The disk before this one is not needed any more, and all of them together need much room.
  [ -z "${loops[linux_at]:-}" ] || { file=$(losetup -nO BACK-FILE "${loops[linux_at]}"); losetup -d "${loops[linux_at]}"; rm "${file:?}"; unset "loops[linux_at]"; }
  linux_at=${#loops[@]}; disk "$1" "label: gpt" "size=40M, type=$esp" "${3:+$3, }size=${linux_size:-900M}, type=$linux, name=fedora" ${4:+"$4"}
  mkfs.vfat "${new}p1" > /dev/null; on=${new}p2
  if [ -n "${2:-}" ]; then
    printf %s "$2" | cryptsetup luksFormat -q --pbkdf pbkdf2 --pbkdf-force-iterations 1000 --key-file - "$on"
    printf %s "$2" | cryptsetup open --allow-discards --key-file - "$on" crumpet-old; on=/dev/mapper/crumpet-old
  fi
  mkfs.btrfs -q "$on"; mount "$on" "$WORK/m"; only "$new"
  # The last ones lie at the end, and have to move.
  for n in {10..85}; do head -c 8M /dev/urandom > "$WORK/m/$n"; done; sync; rm "$WORK"/m/{10..70}; sync; fstrim "$WORK/m"; $real_btrfs filesystem sync "$WORK/m"
  files=$(sums_of "$WORK/m")
  # It is the only one in the firmware's list.
  tr -d - < /proc/sys/kernel/random/uuid > "$WORK/machine-id"
  mount "${new}p1" "$WORK/other"; "$WORK/lib/bootctl" --variables=yes --esp-path="$WORK/other" --only-one; umount "$WORK/other"
  theirs=$(lsblk -dnro PARTUUID "${new}p1"); echo uninitialized > "$WORK/machine-id"; started_from 0
  mount "${new}p1" "$WORK/start"
}
started_from() { printf "\\7\\0\\0\\0\\$1\\0" > "$vars/BootCurrent$of"; } # Which entry of the firmware
mkdir -p "$WORK"/{other,start}; real_btrfs=$(PATH=${PATH#*:} command -v btrfs)
# Where the last of its files lies on the disk, in MiB.
last() { $real_btrfs inspect-internal dump-tree -t dev "$on" | awk '/DEV_EXTENT/ {at = $6 + 0} /chunk_tree_uuid|length/ {for (i = 1; i < NF; i++) if ($i == "length") len = $(i + 1); if (at + len > most) most = at + len} END {print int(most / 1048576)}'; }
sums_of() { (cd "$1" && sha256sum * | sha256sum); }
stops() { umount "$WORK/start" "$WORK/m"; [ ! -e /dev/mapper/crumpet-old ] || cryptsetup close crumpet-old; }
its_parts() { lsblk -dnro PARTUUID "${new}p1" "${new}p2" | sort | xargs; }
# The entry that started it is for that folder instead of "systemd".
entry_for() { python3 -c 'import sys; p, name = sys.argv[1:]; raw = open(p, "rb").read(); was, new = (w.encode("utf-16-le") for w in ("\\systemd\\", f"\\{name}".ljust(9, "\\"))); assert was in raw and len(was) == len(new); open(p, "wb").write(raw.replace(was, new))' "$vars/Boot0000$of" "$1"; }
runs() { look "$new" | jq -r ".running | $1"; }
# Afterwards it has to open again from nothing, and every file has to be right.
still_right() {
  stops; udevadm settle; partx --delete "$new"; partx --add "$new"; udevadm settle; mount "${new}p1" "$WORK/start"
  [ -z "${1:-}" ] || { printf %s "$1" | cryptsetup open --key-file - "${new}p2" crumpet-old; }
  local from=${new}p2; [ -z "${1:-}" ] || from=/dev/mapper/crumpet-old
  $real_btrfs check "$from" > "$WORK/check" 2>&1 && mount "$from" "$WORK/m" && [ "$(sums_of "$WORK/m")" = "$files" ] && $real_btrfs scrub start -B "$WORK/m" > /dev/null && echo yes || echo no
}
ask_for() { ask "$(jq -nc --arg do "$1" --arg d "$new" --arg s "$(seen "$new")" '{$do, disk: $d, seen: $s}')" > "$WORK/said"; tail -n 1 "$WORK/said"; }
# The firmware's list in words, and what comes next: "old ours, next ours"
list() {
  python3 - "$vars" "$of" "$theirs" << 'P'
import itertools, struct, sys, uuid
vars, of, theirs = sys.argv[1:]
def read(name):
    try:
        return open(f"{vars}/{name}{of}", "rb").read()[4:]
    except OSError:
        return b""
who = lambda n: "gone" if not (raw := read(f"Boot{n:04X}")) else "old" if uuid.UUID(theirs).bytes_le in raw else "ours"
# Several of one in a row count as one.
numbers = lambda name: " ".join(key for key, _ in itertools.groupby(who(n) for n, in struct.iter_unpack("<H", read(name))))
print(numbers("BootOrder") + ", next " + numbers("BootNext"))
P
}
node_of() { $real_sfdisk --json "$new" | jq -r --arg name "$1" '.partitiontable.partitions[] | select(.name == $name).node'; }
small='{"shrink": 445644800}' once='{"shrink": 445644800, "first": "once"}'
for locked in "" oldwords; do
  linux_runs 1000M $locked
  is "a Linux that fills the disk${locked:+, encrypted}" "$(what "$new" | cut -d'|' -f4) $(runs '"\(.shrink.why) \(.shrink.encrypted) \(.shrink.least > 200e6) \(.shrink.most > .shrink.least)"')" \
    "room  $([ -n "$locked" ] && echo true || echo false) true true"
  is "  with files where the end will be" "$(($(last) > 480))" 1
  is "  is not made smaller than it can get" "$(put "$new" beside "" "{\"shrink\": $(($(runs .shrink.most) + 1048576))}") $(put "$new" beside "" '{"shrink": 1048576}')" "changed changed"
  is "  nor for the whole disk" "$(put "$new" whole "" '{"shrink": 400000000}')" what
  is "  nor without being asked" "$(put "$new" beside)" changed
  is "  but makes room" "$(put "$new" beside "" "$once") $(right "$new")" "done $(came ./crumpet-once)"
  is "  and comes once, and the old one stays first" "$(tail -n 1 "$WORK/said" | jq -c .notes) $(list)" "[] old ours, next ours"
  is "  and it is written down what was there before" "$(mount "$($real_sfdisk --json "$new" | jq -r '[.partitiontable.partitions[] | select(.type == "'$esp'").node][-1]')" "$WORK/other"; jq -c '[.format, .name == "", (.parts | length), (.system as $s | .parts | index($s) != null), .start]' "$WORK/other/crumpet-came-from.json"; umount "$WORK/other")" '[1,false,2,true,"systemd"]'
  is "  and the number that was made for bootctl is gone" "$(cat "$WORK/machine-id")" uninitialized
  is "  with the files right behind it" "$(table "$new" | jq -r '"\(.[4]) \(.[2] | ascii_downcase)"' | sed -n 3p)" "crumpet-new 4d21b016-b534-45c2-a9fb-5c16e091fd2d"
  is "  and has all it had" "$(still_right $locked)" yes
  rm "$vars/BootNext$of"
  is "  and can be asked for once more" "$(ask_for next) $(list)" '{"done":true} old ours, next ours'
  is "  and can have its room back" "$(runs '.back > 445000000')" true
  # An encrypted one only grows once it is opened again.
  again=; [ -z "$locked" ] || { is "    which takes a restart when it is encrypted" "$(ask_for back)" '{"done":true,"notes":["again"]}'; again=$(still_right $locked); }
  is "    with nothing left of ours" "$(ask_for back) $(table "$new" | wc -l) $(runs .back) $(list)" '{"done":true,"notes":[]} 2 0 old, next '
  is "    and all it had" "$again$(still_right $locked)" "${locked:+yes}yes"
  is "    and nothing to ask for" "$(ask_for next | jq -r .failed)" changed; stops
done

linux_runs 1000M
is "with less for files than there is room" "$(put "$new" beside "" '{"shrink": 445644800, "files": 150}') $(table "$new" | jq 'select(.[4] == "crumpet-new")[1] * 512 <= 150000000')" "done true"; stops
linux_runs 1000M; old=$(seen "$new"); stops; mount -o ro "${new}p2" "$WORK/m"
is "one that is only to be read is left alone" "$(runs .shrink.why)" kind; umount "$WORK/m"
mount "${new}p2" "$WORK/other"; is "so is what is mounted beside it, such as a drive with backups" "$(runs .) $(put "$new" beside "$old" "$small")" "{} changed"; umount "$WORK/other"
linux_runs 1000M oldwords; umount "$WORK/m"; printf oldwords | cryptsetup resize --key-file - --size 1500000 crumpet-old; mkfs.btrfs -qf /dev/mapper/crumpet-old; mount /dev/mapper/crumpet-old "$WORK/m"
is "and one that is encrypted in part" "$(runs .shrink.why)" kind; stops

linux_runs 1100M "" "" "size=60M, type=$linux, name=windows"; mkfs.vfat "${new}p3" > /dev/null; mount "${new}p3" "$WORK/other"
is "nor is that a part of the Linux that runs" "$(runs '.parts | sort | join(" ")')" "$(its_parts)"; umount "$WORK/other"; stops
# Another Linux has its own start partition, and its menu started this one.
linux_runs 1100M "" "" "size=40M, type=$esp, name=another"; mkfs.vfat "${new}p3" > /dev/null; mount "${new}p3" "$WORK/other"
echo 0123456789abcdef0123456789abcdef > "$WORK/machine-id"; "$WORK/lib/bootctl" --variables=yes --esp-path="$WORK/other" --only-one; echo uninitialized > "$WORK/machine-id"; umount "$WORK/other"; started_from 1
is "nor what another one starts from, also if that started it" "$(runs '"\(.parts | sort | join(" ")) \(.start)"')" "$(its_parts) "; started_from 0
is "  only its own" "$(runs .start)" systemd; cp "$vars/Boot0000$of" "$WORK/entry"
for folder in Boot another; do
  entry_for $folder; is "  and not if it is called $folder" "$(runs .start)" ""; cp "$WORK/entry" "$vars/Boot0000$of"
done
folder=$(. /etc/os-release; echo "$ID"); entry_for "$folder"; is "  but if it is called as the system is" "$(runs .start)" "$folder"; cp "$WORK/entry" "$vars/Boot0000$of"
umount "$WORK/start"; is "  what is not mounted is not known to be its own" "$(runs '"\(.parts | join(" ")) \(.start)"')" "$(lsblk -dnro PARTUUID "${new}p2") "
is "where the system itself is" "$(runs .system)" "$(lsblk -dnro PARTUUID "${new}p2")"
cp "$WORK/lib/running-linux" "$WORK/keep"; sed -i 's,^TOP = .*,TOP = {"/"},' "$WORK/lib/running-linux"; is "  is not known if only other files of it are here" "$(runs .system)" ""; mv "$WORK/keep" "$WORK/lib/running-linux"
mount "${new}p1" "$WORK/start"; stops
# Others on the disk: behind ours, and room before it that is just right for one of ours.
linux_runs 1230M "" start=190M "start=1100M, size=60M, type=$linux, name=other"; head -c 60M /dev/urandom > "${new}p3"; other=$(sha256sum < "${new}p3")
is "with another one behind it" "$(put "$new" beside "" "$once")" done
is "  that one stays when the room is given back" "$(ask_for back) $(table "$new" | jq -r '.[4]' | xargs) $([ "$(sha256sum < "${new}p3")" = "$other" ] && echo same)" '{"done":true,"notes":[]} null fedora other same'; stops
linux_runs 1000M; put "$new" beside "" "$once" > /dev/null; mount "$($real_sfdisk --json "$new" | jq -r '[.partitiontable.partitions[] | select(.type == "'$esp'").node][-1]')" "$WORK/other"; mkdir "$WORK/other/EFI/Microsoft"; umount "$WORK/other"
before=$(table "$new"); is "nothing is given back if Windows starts from there by now" "$(ask_for back | jq -r .failed) $([ "$(table "$new")" = "$before" ] && echo same) $(list)" "write same old ours, next ours"
mount_start() { mount "$($real_sfdisk --json "$new" | jq -r '[.partitiontable.partitions[] | select(.type == "'$esp'").node][-1]')" "$WORK/other"; }
mount_start; rmdir "$WORK/other/EFI/Microsoft"; mkdir -p "$WORK/other/loader/entries"; echo "title Another" > "$WORK/other/loader/entries/another.conf"
is "nor if another Linux does, also while that is mounted" "$(ask_for back | jq -r .failed) $([ "$(table "$new")" = "$before" ] && echo same) $(umount "$WORK/other"; udevadm settle; ask_for back | jq -r .failed)" "write same write"; stops
# Without the stick or its file, with the system that is on the disk.
linux_runs 1000M; is "while something goes on nobody looks into the Linux" "$(exec 8> "$WORK/run/lock"; flock 8; runs . 8>&-)" "{}"
put "$new" beside "" "$once" > /dev/null; before=$(table "$new"); echo "$stick" > "$WORK/root"
is "without the stick it can come once more" "$(ask_for next) $(how_far '[.do, .done, .going]')" '{"done":true} ["next",true,false]'
is "  but not be put there" "$(put "$new" beside "" "$once") $([ "$(table "$new")" = "$before" ] && echo same)" "stick same"
from_it=$(losetup --find --show --read-only "$(node_of crumpet-os_9)"); echo "$from_it" > "$WORK/root"
is "  nor be taken away by what is in that partition itself" "$(ask_for back | jq -r .failed) $([ "$(table "$new")" = "$before" ] && echo same)" "what same"
losetup -d "$from_it"; echo "$stick" > "$WORK/root"
is "  from a copy it can" "$(ask_for back) $(table "$new" | wc -l)" '{"done":true,"notes":[]} 2'; echo "${stick}p2" > "$WORK/root"; stops
linux_runs 1000M; put "$new" beside "" "$once" > /dev/null; before=$(table "$new")
mkfs.btrfs -qf "$(node_of crumpet-new)"; mount "$(node_of crumpet-new)" "$WORK/other"
is "nor if somebody looks at the files in it right now" "$(ask_for back | jq -r .failed) $([ "$(table "$new")" = "$before" ] && echo same) $(list)" "write same old ours, next ours"; umount "$WORK/other"
started_from 1
is "nor if it started from there" "$(ask_for back | jq -r .failed) $([ "$(table "$new")" = "$before" ] && echo same)" "write same"; started_from 0
is "  and after that it is" "$(ask_for back) $(table "$new" | wc -l)" '{"done":true,"notes":[]} 2'; stops
# There is room before it for some of ours, and nobody can have that back.
linux_runs 1230M "" "start=270M"; put "$new" beside "" "$once" > /dev/null
is "what went to other room is taken away too" "$(table "$new" | jq -r "select(.[0] * 512 < 270000000)[4] // empty" | xargs) $(ask_for back) $(table "$new" | jq -r '.[4]' | xargs)" 'linux crumpet-os_9 _empty {"done":true,"notes":[]} null fedora'; stops
# The first system behind it, and the spare one before it.
linux_runs 1100M "" "start=110M"; $real_sfdisk -q --append --no-reread --no-tell-kernel "$new" <<< "start=1012M, size=64M, type=$root, name=crumpet-os_9
start=42M, size=64M, type=$root, name=_empty"; partx --update "$new"; udevadm settle
is "a spare one that lies apart is known by its size" "$(table "$new" | jq -rs 'sort_by(.[0])[] | .[4] // "-"' | xargs) $(ask_for back) $(table "$new" | jq -r '.[4] // "-"' | xargs)" '- _empty fedora crumpet-os_9 {"done":true,"notes":[]} - fedora'; stops
# All the room is before it, and it ends anywhere. It must not lose a byte of that.
linux_size=1843205 linux_runs 1100M "" "start=389120" "start=$((389120 + 1843205)), size=8M, type=$linux, name=other"; before=$(table "$new")
is "the end of that Linux stays where it is" "$(ask_for back) $([ "$(table "$new")" = "$before" ] && echo same)" '{"done":true,"notes":[]} same'
$real_sfdisk -q --append --no-reread --no-tell-kernel "$new" <<< "start=100M, size=64M, type=$root, name=crumpet-os_9"; partx --update "$new"; udevadm settle
is "  also when something of ours goes" "$(ask_for back) $([ "$(table "$new")" = "$before" ] && echo same) $(still_right)" '{"done":true,"notes":[]} same yes'; stops
linux_runs 1100M "" "" "size=60M, type=$root, name=_empty"
is "a spare partition of another system is not ours" "$(runs .back) $(ask_for back > /dev/null; table "$new" | wc -l)" "0 3"; stops

for cut in "before filesystem resize" "after filesystem resize" "before --wipe-partitions never" "after --wipe-partitions never"; do
  linux_runs 1000M; echo "$cut" > "$WORK/cut"
  is "the power goes $cut" "$(put "$new" beside "" "$small")" cut; plug_in "$new"
  is "  and that Linux has all it had" "$(still_right) $(list)" "yes old, next "
  less=$small; [ "$(what "$new" | cut -d'|' -f4)" = room ] || less='{}'
  is "  and the next time it works" "$(put "$new" beside "" "$less") $(right "$new") $(still_right)" "done $(came) yes"; stops
done
linux_runs 1000M; echo "after bootctl" > "$WORK/cut"
is "the power goes before the old one is first again" "$(put "$new" beside "" "$once") $(list)" "cut ours old, next "; plug_in "$new"
"$WORK/lib/other-systems" start "$(table "$new" | jq -r 'select(.[2] == "'$esp'")[3]' | tail -n 1)" last
is "  and our first start puts that right" "$(list)" "old ours, next "; stops
linux_runs 1000M; cp "$WORK/lib/other-systems" "$WORK/lib/kept"; sed -i 's/^def start(.*/&\n    sys.exit("The firmware did not keep it.")/' "$WORK/lib/other-systems"
is "when the firmware keeps no order, ours is not in the list" "$(put "$new" beside "" "$once") $(tail -n 1 "$WORK/said" | jq -c .notes) $(list)" 'done ["order"] old, next '
is "  nor does it wait for a proof" "$(mount "$($real_sfdisk --json "$new" | jq -r '[.partitiontable.partitions[] | select(.type == "'$esp'").node][-1]')" "$WORK/other"; ls "$WORK/other" | grep -c once; umount "$WORK/other")" 0; mv "$WORK/lib/kept" "$WORK/lib/other-systems"; stops
for cut in "before --wipe-partitions never" "after --wipe-partitions never"; do
  linux_runs 1000M; put "$new" beside "" "$once" > /dev/null; echo "$cut" > "$WORK/cut"
  is "the power goes $cut, while the room is given back" "$(ask_for back | jq -r '.failed // "cut"') $(list)" "cut old, next "; plug_in "$new"
  is "  and that Linux has all it had" "$(still_right)" yes
  is "  and the next time it works" "$(ask_for back) $(table "$new" | wc -l) $(runs .back) $(still_right)" '{"done":true,"notes":[]} 2 0 yes'; stops
done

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
