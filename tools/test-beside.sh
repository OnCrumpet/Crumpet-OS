#!/bin/bash
# test-beside.sh
# Checks, in seconds and without a virtual machine, that Crumpet OS only touches partitions of its own when
# another system is on the same disk. The scripts, sfdisk and systemd-repart are the real ones, and the disk is a
# file. That an update, and erasing on a running device, leave the others alone is for "beside" in test-updates.sh.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
export WORK=$work PATH=$PATH:/usr/sbin; mkdir "$work"/{bin,lib,sys}
for one in sfdisk systemd-repart jq; do command -v $one > /dev/null || { echo "$one is missing."; exit 1; }; done
real=$(command -v sfdisk)
stub() { cat > "$work/bin/$1"; chmod +x "$work/bin/$1"; }
# What is named in "cut" ends the script there, like a plug that is pulled: "before WHAT" or "after WHAT".
for one in sfdisk systemd-repart; do
  stub $one <<< "#!/bin/bash
line=\"$one \$*\"; case \" \$* \" in *\" -N \"*) typed=\$(cat); line+=\" \$typed\" ;; esac; echo \"\$line\" >> \"\$WORK/did\"
at() { [ ! -e \"\$WORK/cut\" ] || { read -r when what < \"\$WORK/cut\"; [[ \$when != \$1 || \$line != *\"\$what\"* ]] || { kill -9 \$PPID; exit 9; }; }; }
at before; $(command -v $one) \"\$@\" <<< \"\${typed:-}\"; ok=\$?; at after; exit \$ok"
done
stub findmnt <<< $'#!/bin/bash\necho "$WORK/disk2"'
stub lsblk <<< $'#!/bin/bash\necho disk'
stub bootctl <<< $'#!/bin/bash\necho "$WORK/boot"'
stub systemd-factory-reset <<< $'#!/bin/bash\n[ -e "$WORK/erase" ] && echo on || echo off'
stub data <<< $'#!/bin/bash\necho "data $*" >> "$WORK/did"'
cp -r "$top/mkosi.extra/usr/lib/crumpet-os/partitions" "$work/lib/"
for script in spare prepare-partitions; do
  sed "s,/usr/lib/crumpet-os/data,data,; s,/usr/lib/crumpet-os,$work/lib,g; s,/usr/lib/systemd/systemd-factory-reset,systemd-factory-reset,
    s,/sys/class/block,$work/sys,; s,disk=/dev/,disk=$work/,; s,\[ -b ,[ -n ,; s,/run/crumpet-data-again,$work/again," "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$work/lib/$script"
done
export PATH=$work/bin:$PATH
for n in {1..20}; do mkdir "$work/sys/disk$n"; echo $n > "$work/sys/disk$n/partition"; done

esp=C12A7328-F81F-11D2-BA4B-00A0C93EC93B var=4D21B016-B534-45C2-A9FB-5C16E091FD2D
usr=8484680C-9521-48C6-9C11-B0720656F69E swap=0657FD6D-A4AB-43C4-84E5-0933C84B4F4F windows=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7
case $(uname -m) in aarch64) root=B921B045-1DF0-41C3-AF44-4C6F280D3FAE ;; *) root=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 ;; esac

failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: \"$2\", not \"$3\""; failed=1; }; }
disk() { # [LINE...]: Crumpet OS as it was written to a disk of 64 GB, and then these, as sfdisk takes them
  rm -f "$work"/{disk,did,cut,erase}; truncate -s 64G "$work/disk"
  printf '%s\n' "label: gpt" "size=2GiB, type=$esp" "size=6GiB, type=$root, name=crumpet-os_1" "$@" | $real -q "$work/disk" || exit 1
  # Something at the beginning and the end of each.
  while read -r start size; do
    for at in "$start" $((start + size - 8)); do printf 'kept %s' "$at" | dd of="$work/disk" bs=512 seek="$at" conv=notrunc status=none; done
  done < <($real --json "$work/disk" | jq -r '.partitiontable.partitions[] | "\(.start) \(.size)"')
  others=$(theirs)
}
# All that the list says of the partitions that were there from the beginning, and what is in them.
theirs() {
  $real --json "$work/disk" | jq -c '.partitiontable.partitions[] |
    select((.name // "") | test("^(crumpet-(data|new|os_.*)|_empty)$") | not)' | while read -r one; do
    echo "$one"
    read -r start size < <(jq -r '"\(.start) \(.size)"' <<< "$one")
    for at in "$start" $((start + size - 8)); do dd if="$work/disk" bs=512 skip="$at" count=1 status=none | tr -d '\0'; echo; done
  done
}
unchanged() { is "  and all others are as they were" "$(theirs | sha256sum)" "$(sha256sum <<< "$others")"; }
start() { : > "$work/did"; bash "$work/lib/prepare-partitions" > "$work/log" 2>&1; } 2>/dev/null
# Ours, apart from the running one: name, type and size in GB.
ours() {
  $real --json "$work/disk" | jq -r --arg root $root --arg var $var '[.partitiontable.partitions[2:][] | select((.name // "") |
    test("^(crumpet-(data|new|os_.*)|_empty)$")) | "\(.name) \(if .type == $root then "root" elif .type == $var then "var" else .type end) \(.size / 2097152 | floor)"] | join(", ")'
}
did() { grep -c -- "$1" "$work/did"; }
spare() { bash -c 'fail() { echo "$1" >&2; exit 1; }; . "$WORK/lib/spare"; find_spare > /dev/null; echo "${spare##*/}"' 2>&1; }

disk; start
is "alone on the disk, it makes its two" "$? $(ours)" "0 _empty root 6, crumpet-new var 49"
before=$(sha256sum < <(head -c 1M "$work/disk")); start
is "  once" "$? $(did systemd-repart) $(sha256sum < <(head -c 1M "$work/disk"))" "0 0 $before"

# Those of another Linux, one without a name, and Windows.
beside=("size=5GiB, type=$root" "size=7GiB, type=$root, name=other" "size=3GiB, type=$var, name=other-var" "size=1GiB, type=$swap"
  "size=1GiB, type=$esp, name=other-start" "size=4GiB, type=$windows, name=\"Basic data partition\"" "size=2GiB, type=$usr, name=other-usr")
disk "${beside[@]}"; is "nine partitions are there" "$($real --json "$work/disk" | jq '.partitiontable.partitions | length')" 9
start; is "beside other systems it makes its own two" "$? $(ours)" "0 _empty root 6, crumpet-new var 26"; unchanged
is "an update goes to its own" "$(spare)" disk10
name() { $real -q --part-label "$work/disk" "$1" "$2"; } # Without "sfdisk" being cut.
name 11 crumpet-data; start; is "the next start changes nothing" "$? $(did systemd-repart) $(ours)" "0 0 _empty root 6, crumpet-data var 26"; unchanged
touch "$work/erase"; start
is "erasing makes the place for files anew" "$? $(did "data forget") $(ours)" "0 1 _empty root 6, crumpet-new var 26"; unchanged
disk "${beside[@]}" "size=6GiB, type=$root, name=_empty" "size=12GiB, type=$var, name=crumpet-data"; touch "$work/erase"; start
is "  as large as it was, so that room that was left stays" "$? $(ours)" "0 _empty root 6, crumpet-new var 12"; unchanged

for what in "before systemd-repart" "after systemd-repart" "after type=$root" "after type=$var"; do
  disk "${beside[@]}"; echo "$what" > "$work/cut"; start; is "the power goes $what, the first time" "$?" 137
  rm "$work/cut"; start; is "  and the next start puts it right" "$? $(ours)" "0 _empty root 6, crumpet-new var 26"; unchanged
done
made_up=$(sed -n 's/^Type=//p' "$work/lib/partitions/data/20-data.conf" | tr a-f A-F)
for what in "before -N 11" "after type=$made_up" "before systemd-repart" "after systemd-repart"; do
  disk "${beside[@]}"; start; name 11 crumpet-data; touch "$work/erase"
  echo "$what" > "$work/cut"; start; is "the power goes $what, while erasing" "$?" 137
  rm "$work/cut"; start; is "  and the next start puts it right" "$? $(ours)" "0 _empty root 6, crumpet-new var 26"; unchanged
done

# What systemd-sysupdate calls a system that is half written. It depends on "root", and only has to be another.
half=11111111-2222-4333-8444-555555555555
disk "${beside[@]}"; start; name 10 crumpet-os_2; $real -q --part-type "$work/disk" 10 $half; start
is "an update that was cut off is marked empty" "$? $(ours)" "0 _empty root 6, crumpet-new var 26"; unchanged
disk "size=6GiB, type=$usr, name=_empty" "size=5GiB, type=$root, name=_empty"; before=$($real -d "$work/disk"); start
is "an empty one of another kind, or too small, is not ours" "$? $($real -d "$work/disk" | head -n "$(wc -l <<< "$before")")" "0 $before"
is "  and added packages do not go there" "$(spare)" disk5
disk "${beside[@]}"; is "without one of its own, an update goes nowhere" "$(spare)" "There is no second system partition."
disk "size=6GiB, type=$root, name=_empty" "size=6GiB, type=$root, name=crumpet-os_2"
is "one with a version in it comes before an empty one" "$(spare)" disk4

disk "${beside[@]}" "size=25GiB, type=$windows"; before=$($real -d "$work/disk"); start; ok=$?
is "without enough room it fails" "$([ $ok != 0 ] && echo yes) $($real -d "$work/disk")" "yes $before"; unchanged

# Which start files are mounted: those this start came from, whatever comes first on the disk.
mounts() { # ID of that partition, as the firmware has it, and the kernel's options
  local at; at=$(mktemp -d "$work/mounts.XXXX")
  [ -z "$1" ] || { printf '\6\0\0\0'; printf %s "$1" | sed 's/./&\x00/g'; printf '\0\0'; } > "$at/LoaderDevicePartUUID-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f"
  echo "${2:-quiet}" > "$at/cmdline"
  sed "s,/sys/firmware/efi/efivars,$at,; s,/proc/cmdline,$at/cmdline,; s,/etc/initrd-release,$at/initrd-release," \
    "$top/mkosi.extra/usr/lib/systemd/system-generators/crumpet-os-start-files" > "$at/generator"
  mkdir "$at/out"; bash "$at/generator" "$at/out"; echo "$? $(sed -n 's/^What=//p' "$at/out/boot.mount" 2>/dev/null)$([ ! -L "$at/out/local-fs.target.wants/boot.automount" ] || echo " when needed")"
}
id=2AD1AB5C-3AF9-4958-A577-21D674469F5A
is "the start files that are mounted are those it started from" "$(mounts $id)" "0 /dev/disk/by-partuuid/${id,,} when needed"
is "  and none on a stick" "$(mounts $id "quiet systemd.gpt_auto=no")" "0 "
is "  and systemd decides if that is not known" "$(mounts "")$(mounts ../../x)" "0 0 "

# What the install stick says about a disk before it is erased.
found() { bash -c "$(sed -n '/^found_on() {/,/^}/p' "$top/mkosi.extra/usr/lib/crumpet-os/installing")"$'\nlsblk() { cat; }; found_on x' <<< "$1" | paste -sd,; }
ext4="ext4 0fc63daf-8483-4772-8e79-3d69d8477de4 " ntfs="ntfs ${windows,,} Basic\x20data\x20partition" reserved=" e3c9e316-0b5c-4db8-817d-f92df00215ae Microsoft\x20reserved\x20partition"
crumpet=$'vfat c12a7328-f81f-11d2-ba4b-00a0c93ec93b esp\nerofs 4f68bce3-e8cd-4db1-96e7-fbcaf984b709 crumpet-os_1\ncrypto_LUKS 4d21b016-b534-45c2-a9fb-5c16e091fd2d crumpet-data'
is "the install stick finds Windows" "$(found $'\n'"$reserved"$'\n'"$ntfs")" Windows
is "  also with BitLocker" "$(found "BitLocker ${windows,,} x")" Windows
is "  and Linux" "$(found "$ext4")" Linux
is "  and Crumpet OS, which is no other Linux" "$(found "$crumpet")" "Crumpet OS"
is "  and all three" "$(found "$crumpet"$'\n'"$ext4"$'\n'"$reserved")" "Windows,Linux,Crumpet OS"
is "  and nothing on a data disk or an empty one" "$(found "$ntfs")$(found "")" ""

[ $failed = 0 ] && echo "All as it should be." || echo "Something failed."
exit $failed
