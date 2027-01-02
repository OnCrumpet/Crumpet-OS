#!/bin/bash
# install-from-linux.sh FILE [-]
# Installs Crumpet OS from a Linux that is running, without a stick. FILE is an install- file of a release, unpacked.
# What is in it does the work, so this system only needs erofs, loop devices and util-linux. As root.
#
# With "-" it reads a request, one line of JSON for /usr/lib/crumpet-os/installer, which says there what it takes and
# what it answers:
#   {"do": "look"}      which disks there are, and what can be done with each. The same without "-"
#   {"do": "put", ...}  puts it there. With "shrink" it makes this Linux smaller first, if that has Btrfs
# It is read and not an argument, as everyone on this system can see those, and a passphrase can be in it.
#
# The disk that this Linux runs from can only be used next to it ("beside"), another disk also as a whole.
#
# Crumpet Fetch can do it in the same way: docs/FROM-MARKET.md.
set -euo pipefail
if [ $# -lt 1 ] || [ ! -f "$1" ]; then sed -n '2,14s/^# \?//p' "$0"; exit 2; fi
[ "$(id -u)" = 0 ] || { echo "This needs root, to write to a disk." >&2; exit 1; }
# Nothing that is mounted here is seen outside, and all of it goes when this ends.
[ "${CRUMPET_APART:-}" = yes ] || CRUMPET_APART=yes exec unshare --mount --propagation private "$0" "$@"
request='{"do": "look"}'
case ${2:-} in "") ;; -) IFS= read -r request || [ -n "$request" ] || { echo "No request on the standard input." >&2; exit 2; } ;; *) echo "Only \"-\", and the request on the standard input." >&2; exit 2 ;; esac

disk=$(losetup --find --show --partscan --read-only "$1")
# It is let go as soon as nothing uses it any more, which is when this ends.
trap 'losetup --detach "$disk"' EXIT
udevadm settle
system=$(lsblk -nrpo NAME,PARTLABEL "$disk" | awk '$2 == "crumpet-stick" {print $1}')
[ -b "$system" ] || { echo "This is no install- file of Crumpet OS." >&2; exit 1; }
root=/run/crumpet-install/system
mkdir -p "$root"
mount -t erofs -o ro "$system" "$root"
for one in dev proc sys run; do mount --rbind "/$one" "$root/$one"; done
mount -t tmpfs tmpfs "$root/tmp"
mount -t tmpfs tmpfs "$root/var"
# Or systemd's programs do nothing in there, such as waiting for udev.
chroot "$root" /usr/bin/env -i PATH=/usr/bin LANG=C.UTF-8 SYSTEMD_IGNORE_CHROOT=1 /usr/lib/crumpet-os/installer < <(printf '%s\n' "$request")
