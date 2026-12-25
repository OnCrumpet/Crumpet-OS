#!/bin/bash
# try-stick.sh IMAGE STICK
# Makes a stick to try Crumpet OS on a device without changing anything on it. IMAGE is an install- file,
# unpacked or not (.xz). STICK is a file to be written to a USB stick of 16 GB or more.
#
# The disks inside the device cannot be written to while it runs, and everything done in it is gone after a
# restart. What it finds out about the device is in crumpet-report.txt, in the first partition of the stick.
# Needs mtools, jq, and objcopy.
set -euo pipefail
[ $# -eq 2 ] || { sed -n '2,9s/^# \?//p' "$0"; exit 2; }
image=$1 stick=$2
. "$(dirname "$0")/stick.sh"

options+=" crumpet.try"
# What would leave something behind in the device: erasing and the random seed in its firmware, keys in its
# security chip, and the time in its clock, which Windows keeps in another way.
off="crumpet-os-reset.service factory-reset.target systemd-boot-random-seed.service systemd-timesyncd.service
  systemd-tpm2-setup-early.service systemd-tpm2-setup.service"
# What makes no sense on a stick. The repair screen would take a slow one for a broken system.
off+=" crumpet-os-starts.service crumpet-os-home.service crumpet-os-quiet.timer
  crumpet-os-room.service crumpet-os-room.timer"
for unit in $off; do
  options+=" systemd.mask=$unit"
done
# Moved to where it is not found by itself. Started in the ordinary way, it would make a data
# partition, and might take one that a disk inside has under the same name.
mcopy -i "$stick@@$start" "$work/kernel.efi" ::/crumpet-try.efi
mdel -i "$stick@@$start" "::/EFI/Linux/$kernel"
printf 'title Try Crumpet OS without changing this device\nefi /crumpet-try.efi\noptions %s\n' "$options" > "$work/entry"
printf 'default crumpet-try.conf\ntimeout 3\nauto-entries no\neditor no\n' > "$work/loader"
mmd -D s -i "$stick@@$start" ::/loader ::/loader/entries 2>/dev/null || true
mcopy -o -i "$stick@@$start" "$work/entry" ::/loader/entries/crumpet-try.conf
mcopy -o -i "$stick@@$start" "$work/loader" ::/loader/loader.conf
echo "Now write $stick to a USB stick."
