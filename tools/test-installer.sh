#!/bin/bash
# test-installer.sh
# Checks, in seconds and without a virtual machine, what the installer says about a disk and what it does to one.
# Runs as root, on loop devices: the scripts, sfdisk and systemd-repart are the real ones, only much smaller sizes.
# That what it makes starts is for "screens" and "beside" in test-sticks.sh.
set -uo pipefail
[ "$(id -u)" = 0 ] || { echo "This needs root, for loop devices."; exit 1; }
top=$(dirname "$(dirname "$(readlink -f "$0")")")
for one in sfdisk systemd-repart jq losetup mdir mkfs.vfat mkfs.ext4 mkfs.ntfs; do command -v $one > /dev/null || { echo "$one is missing."; exit 1; }; done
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
at() { [ ! -e \"\$WORK/cut\" ] || { read -r when what < \"\$WORK/cut\"; [[ \$when != \$1 || \"$one \$*\" != *\"\$what\"* ]] || { kill -9 -- -\$(cat \"\$WORK/pid\"); exit 9; }; }; }
at before \"\$@\"; $run \"\$@\"; ok=\$?; at after \"\$@\"; exit \$ok"
done
stub findmnt <<< $'#!/bin/bash\ncat "$WORK/root"'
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
sed -i "s,/run/crumpet-install,$WORK/run,; s/%A/9/" "$WORK"/lib/install.d/*
for script in installing installer; do
  sed "s,/usr/lib/crumpet-os,$WORK/lib,g; s,/usr/lib/os-release,$WORK/os-release,; s,/run/crumpet-install,$WORK/run,
    s/== \"disk\" && \$1 !~ .zram|loop|ram./== \"loop\"/; s/echo 3 > .proc.sys.vm.drop_caches/true/
    s/1 << 30/1 << 20/; s/20 << 30/200 << 20/; s/32 << 30/300 << 20/; s/steady 3/steady 1/" "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$WORK/lib/$script"
done
# Only the disks of this test: whoever runs it may have others.
echo 'all_disks() { cat "$WORK/disks"; }' >> "$WORK/lib/installing"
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
put() { # DISK HOW [SEEN]
  ask "$(jq -nc --arg d "$1" --arg h "$2" --arg s "${3:-$(seen "$1")}" '{do: "put", disk: $d, how: $h, seen: $s, language: "de", aloud: true}')" > "$WORK/said" 2>/dev/null
  tail -n 1 "$WORK/said" | jq -r 'if .done then "done" else .failed // "cut" end'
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
  rm "$WORK/cut"; umount "$WORK"/run/* 2>/dev/null; partx -u "$2"; udevadm settle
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
both 900M; mount "${new}p4" "$WORK/m"; only "$new"; is "one in use" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "used changed"; umount "$WORK/m"
disk 800M; only "$new" "$empty"; is "another disk has Crumpet OS" "$(what "$new" | cut -d'|' -f1) $(put "$new" whole)" "elsewhere changed"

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
