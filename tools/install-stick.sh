#!/bin/bash
# install-stick.sh IMAGE STICK [--batch] [--memory GB] [--disk GB] [--needs "wifi bluetooth"]
# Makes an install stick out of an image. IMAGE is a disk- file, unpacked or not (.xz). STICK is a file to be
# written to a USB stick of 16 GB or more, as the image itself is. A release has such sticks ready, as install- files.
#
# It starts into the installer, where a person chooses what to do: put that same Crumpet OS on a disk of the
# device, or only try it. With one of these it does so by itself instead, in plain text, for setting up many boxes:
#
# --batch   does not ask before it ERASES the disk of the device
# --memory, --disk, --needs   stops when a box has less than this, and without --batch waits for Enter
#
# A line about each of those boxes is added to boxes.csv, in the first partition of the stick.
# Needs mtools, jq, and objcopy.
set -euo pipefail
[ $# -ge 2 ] || { sed -n '2,13s/^# \?//p' "$0"; exit 2; }
image=$1 stick=$2; shift 2
ask=yes memory=0 disk=0 needs= text=no
gb() { [[ ${1:-} =~ ^[1-9][0-9]*$ ]] || { echo "\"${1:-}\" is not a number of GB." >&2; exit 2; }; }
while [ $# -gt 0 ]; do
  text=yes
  case $1 in
    --batch) ask=no; shift ;;
    --memory) gb "${2:-}"; memory=$2; shift 2 ;;
    --disk) gb "${2:-}"; disk=$2; shift 2 ;;
    --needs) [[ ${2:-} =~ ^(wifi|bluetooth)(\ (wifi|bluetooth))*$ ]] || { echo "Only wifi and bluetooth can be needed." >&2; exit 2; }; needs=$2; shift 2 ;;
    *) echo "What is $1?" >&2; exit 2 ;;
  esac
done
. "$(dirname "$0")/stick.sh"

# A device gets the one the image came with.
mcopy -i "$stick@@$start" ::/loader/loader.conf "$work/own"
mcopy -o -i "$stick@@$start" "$work/own" ::/loader/loader.conf.own
if [ $text = yes ]; then
  # The letters are twice the usual size, to be read from where one stands, and no graphics driver comes in later
  # and changes the size of the screen.
  way crumpet-install "Install Crumpet OS on this device" "crumpet.install systemd.unit=crumpet-os-put-on.service nomodeset fbcon=font:TER16x32" $try_never
else
  way crumpet-install "Install Crumpet OS" "crumpet.install systemd.unit=crumpet-installer.target" $try_never
  way_to_try
fi
first crumpet-install 0
printf 'kernel=%s\nask=%s min_memory_gb=%s min_disk_gb=%s needs="%s"\n' "$kernel" "$ask" "$memory" "$disk" "$needs" > "$work/conf"
mcopy -o -i "$stick@@$start" "$work/conf" ::/crumpet-install.conf
echo "Now write $stick to a USB stick."
