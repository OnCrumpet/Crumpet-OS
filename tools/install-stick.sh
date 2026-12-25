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
gb() { [[ ${1:-} =~ ^[1-9][0-9]*$ ]] || { echo "\"${1:-}\" is not a number of GB." >&2; exit 2; }; }
while [ $# -gt 0 ]; do
  case $1 in
    --batch) ask=no; shift ;;
    --memory) gb "${2:-}"; memory=$2; shift 2 ;;
    --disk) gb "${2:-}"; disk=$2; shift 2 ;;
    --needs) [[ ${2:-} =~ ^(wifi|bluetooth)(\ (wifi|bluetooth))*$ ]] || { echo "Only wifi and bluetooth can be needed." >&2; exit 2; }; needs=$2; shift 2 ;;
    *) echo "What is $1?" >&2; exit 2 ;;
  esac
done
. "$(dirname "$0")/stick.sh"
switch_off

# Nothing is kept on the stick, and its partitions stay as they are. The letters are twice the usual
# size, to be read from where one stands, and no graphics driver comes in later and changes the size
# of the screen.
options+=" crumpet.install systemd.unit=crumpet-os-put-on.service nomodeset fbcon=font:TER16x32"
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
