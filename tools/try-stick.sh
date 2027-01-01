#!/bin/bash
# try-stick.sh IMAGE STICK
# Makes a stick that only tries Crumpet OS on a device, without changing anything on it. The installer's stick can do
# that too: this one is for giving to someone who must not install by mistake. IMAGE is a disk- file,
# unpacked or not (.xz). STICK is a file to be written to a USB stick of 16 GB or more.
#
# The disks inside the device cannot be written to while it runs, and everything done in it is gone after a
# restart. What it finds out about the device is in crumpet-report.txt, in the first partition of the stick.
# Needs mtools, jq, and objcopy.
set -euo pipefail
[ $# -eq 2 ] || { sed -n '2,10s/^# \?//p' "$0"; exit 2; }
image=$1 stick=$2
. "$(dirname "$0")/stick.sh"
way_to_try
first crumpet-try 3
echo "Now write $stick to a USB stick."
