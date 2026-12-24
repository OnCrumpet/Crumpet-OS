#!/bin/bash
# install-stick.sh IMAGE STICK [--batch] [--memory GB] [--disk GB] [--needs "wifi bluetooth"]
# Makes an install stick out of an image: whatever is started from it gets that same Crumpet OS on
# its own disk. IMAGE is an install- file, unpacked or not (.xz). STICK is a file to be written
# to a USB stick of 16 GB or more, as the image itself is.
#
# --batch   for setting up many boxes: does not ask before it ERASES the disk of the device
# --memory, --disk, --needs   stops when a box has less than this
#
# A line about each box is added to boxes.csv, in the first partition of the stick.
# Needs mtools, jq, and objcopy.
set -euo pipefail
[ $# -ge 2 ] || { sed -n '2,13s/^# \?//p' "$0"; exit 2; }
image=$1 stick=$2; shift 2
ask=yes memory=0 disk=0 needs=
while [ $# -gt 0 ]; do
  case $1 in
    --batch) ask=no; shift ;;
    --memory) memory=$(($2)); shift 2 ;;
    --disk) disk=$(($2)); shift 2 ;;
    --needs) [[ $2 =~ ^[a-z\ ]*$ ]]; needs=$2; shift 2 ;;
    *) echo "What is $1?" >&2; exit 2 ;;
  esac
done
[ ! -b "$stick" ] || { echo "Give a file, and write that to the stick." >&2; exit 2; }
case $image in *.xz) xz -T0 -dc "$image" > "$stick" ;; *) cp --sparse=always "$image" "$stick" ;; esac

work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
sfdisk --json "$stick" > "$work/parts"
part() { jq -r ".partitiontable.partitions[] | select(.type == \"$1\") | .$2" "$work/parts"; }
start=$(($(part C12A7328-F81F-11D2-BA4B-00A0C93EC93B start) * 512))
root=$(part 4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 uuid)
export MTOOLS_SKIP_CHECK=1
kernel=$(mdir -b -i "$stick@@$start" ::/EFI/Linux | grep -o 'crumpet-os_.*\.efi')
mcopy -i "$stick@@$start" "::/EFI/Linux/$kernel" "$work/kernel.efi"
objcopy -O binary --only-section=.cmdline --set-section-flags .cmdline=alloc "$work/kernel.efi" "$work/cmdline"
# The system on the stick by its own number: a device that already has Crumpet OS has another one
# with the same name. Nothing is kept on the stick, and its partitions stay as they are. The
# letters are twice the usual size, to be read from where one stands, and no graphics driver comes
# in later and changes the size of the screen.
options=$(tr -d '\0' < "$work/cmdline" | sed "s/root=[^ ]*/root=PARTUUID=${root,,}/")
options+=" crumpet.install systemd.unit=crumpet-os-put-on.service systemd.volatile=state fstab=no systemd.gpt_auto=no systemd.mask=systemd-repart.service nomodeset fbcon=font:TER16x32"
printf 'title Install Crumpet OS on this device\nefi /EFI/Linux/%s\noptions %s\n' "$kernel" "$options" > "$work/entry"
printf 'default crumpet-install.conf\ntimeout 0\n' > "$work/loader"
printf 'ask=%s min_memory_gb=%s min_disk_gb=%s needs="%s"\n' "$ask" "$memory" "$disk" "$needs" > "$work/conf"
# put-on gives a device the one the image came with.
mcopy -i "$stick@@$start" ::/loader/loader.conf "$work/own"
mcopy -o -i "$stick@@$start" "$work/own" ::/loader/loader.conf.own
mmd -D s -i "$stick@@$start" ::/loader ::/loader/entries 2>/dev/null || true
mcopy -o -i "$stick@@$start" "$work/entry" ::/loader/entries/crumpet-install.conf
mcopy -o -i "$stick@@$start" "$work/loader" ::/loader/loader.conf
mcopy -o -i "$stick@@$start" "$work/conf" ::/crumpet-install.conf
echo "Now write $stick to a USB stick."
