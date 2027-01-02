#!/bin/bash
# install-from-linux.sh FILE|DISK [-]
# Installs Crumpet OS from a Linux that is running, without a stick. FILE is an install- file of a release, unpacked.
# What is in it does the work, so this system only needs erofs, loop devices and util-linux. As root.
#
# With "-" it reads a request, one line of JSON for /usr/lib/crumpet-os/installer, which says there what it takes and
# what it answers:
#   {"do": "look"}      which disks there are, and what can be done with each. The same without "-"
#   {"do": "put", ...}  puts it there. With "shrink" it makes this Linux smaller first, if that has Btrfs
#   {"do": "next", ...}, {"do": "back", ...}  has it come once more, or takes it away
# For the last two and "look", DISK is enough: the disk that this Linux runs from, such as /dev/sda, with Crumpet OS behind it.
# Crumpet OS's own system is used then. "back" deletes that, so it works from a copy. That needs up to 6 GB in
# /var/lib/crumpet-install, and stays there until all is given back, as "back" may have to be asked again after a restart.
# It is read and not an argument, as everyone on this system can see those, and a passphrase can be in it.
#
# The disk that this Linux runs from can only be used next to it ("beside"), another disk also as a whole.
#
# Crumpet Fetch can do it in the same way: docs/FROM-MARKET.md.
set -euo pipefail
if [ $# -lt 1 ] || ! [ -f "$1" -o -b "$1" ]; then sed -n '2,18s/^# \?//p' "$0"; exit 2; fi
[ "$(id -u)" = 0 ] || { echo "This needs root, to write to a disk." >&2; exit 1; }
# Nothing that is mounted here is seen outside, and all of it goes when this ends.
[ "${CRUMPET_APART:-}" = yes ] || CRUMPET_APART=yes exec unshare --mount --propagation private "$0" "$@"
request='{"do": "look"}'
case ${2:-} in "") ;; -) IFS= read -r request || [ -n "$request" ] || { echo "No request on the standard input." >&2; exit 2; } ;; *) echo "Only \"-\", and the request on the standard input." >&2; exit 2 ;; esac

work=/run/crumpet-install
root=$work/system keep=/var/lib/crumpet-install disk= back=
mkdir -p "$root"
[[ $request != *'"back"'* ]] || back=yes
# What "look" tells to who was away meanwhile, see installer. Kept first, as whoever asked may not listen any more.
say() {
  if [ -n "$disk$back" ]; then printf '{"do":"back","disk":"%s",%s}\n' "$disk" "$1" > "$work/now.new" && mv -T "$work/now.new" "$work/now"; fi
  echo "{$1}" 2> /dev/null || true
}
failed() { # WHY DETAIL
  local said="\"failed\":\"$1\",\"detail\":\"$2\""
  # What somebody else is doing is not touched.
  if [ -n "$back" ] && [ "$1" != twice ]; then say "$said"; else echo "{$said}" 2> /dev/null || true; fi
  exit 1
}
# Without the system of Crumpet OS there is still something to tell.
only_now() { # GOING
  [[ $request == *'"look"'* ]] || failed changed "There is no Crumpet OS on this disk."
  local now=null
  [ ! -s "$work/now" ] || { now=$(< "$work/now"); now="${now%\}},\"going\":$1}"; }
  echo "{\"now\":$now,\"disks\":[]}"; exit 0
}
# open OPTIONS FILE: as a loop device, $loop
open() { loop=$(losetup --find --show --read-only "$@") && trap 'losetup --detach "$loop" 2>/dev/null || true' EXIT && { udevadm settle || true; }; }
# From now on it goes by itself when nothing uses it any more, however this ends.
mounted() { mount -t erofs -o ro "$1" "$root" && losetup --detach "$loop"; }
# What is on it runs as root. So never from a stick that somebody plugged in, whatever its partitions are called.
ours() {
  local at from
  [[ $disk =~ ^/dev/[a-zA-Z0-9]+$ ]] && [ ! -e "/sys/class/block/${disk##*/}/partition" ] || return
  for at in /sysroot /; do # The first one is where Fedora's Atomic Desktops have it. Their / is on no disk.
    from=$(findmnt -nvo SOURCE "$at") && [ -b "$from" ] && lsblk -nrspo NAME "$from" | grep -Fx "$disk" > /dev/null && return
  done
  return 1
}
if [ -b "$1" ]; then
  disk=$(readlink -f "$1")
  ours || { echo "This Linux does not run from $1." >&2; exit 1; }
fi
# Whoever looks can have the partition open, and then "back" cannot take it away. Only for root, or anybody could hold it.
(umask 077; : >> "$work/disk.lock"); chmod 600 "$work/disk.lock"; exec 6< "$work/disk.lock"
if [ -n "$back" ]; then flock -w 20 6 || failed twice ""; else flock -sn 6 || { [[ $request == *'"look"'* ]] || failed twice ""; only_now true; }; fi

if [ -z "$disk" ]; then
  open --partscan "$1"
  system=$(lsblk -nrpo NAME,PARTLABEL "$loop" | awk '$2 == "crumpet-stick" {print $1}')
  [ -b "$system" ] || { echo "This is no install- file of Crumpet OS." >&2; exit 1; }
  mounted "$system"
else
  # The newest first. Not one that was never finished, which has a type of its own, see half_any in installing.
  systems=$(lsblk -nrpo PARTLABEL,NAME,PARTTYPE "$disk" | awk '$1 ~ /^crumpet-os_/ && $3 !~ /^5b3f0e0c-7a0e-4f0b-9a55-/ {print $1, $2}' | sort -rV | cut -d" " -f2)
  if [ -n "$back" ]; then
    trap '' PIPE # It goes on to the end, as the installer does, also if nobody listens any more.
    say "\"at\":\"$([ -n "$systems" ] && echo copying || echo writing)\",\"percent\":0"
    mkdir -p "$keep" && chmod 700 "$keep" || failed write "There can be no copy in $keep."
  elif [ -e "$keep" ] && grep -qs '"do":"back".*"done":true' "$work/now" && ! grep -q '"again"' "$work/now"; then
    rm -f "$keep"/{new,system} # Nobody needs it any more, and whoever made it was ended before this.
  fi
  found=
  for system in $systems; do
    if [ -n "$back" ]; then
      # Some seconds, or minutes on a slow disk.
      rm -f "$keep"/{new,system}
      [ "$(df --output=avail -B1 "$keep" | tail -n 1)" -gt "$(blockdev --getsize64 "$system")" ] || failed room "There is not enough room in $keep."
      # On the disk under its name before the partition goes: after a power cut it is all there is.
      dd if="$system" of="$keep/new" bs=4M conv=sparse,fsync status=none && mv "$keep/new" "$keep/system" && sync -f "$keep" ||
        { rm -f "$keep/new"; failed write "It could not be copied."; }
      system=$keep/system
    fi
    # As a loop device, since the partition itself would then count as in use.
    open "$system" || failed write "It could not be opened."
    # One whose beginning an update left broken cannot be opened. Then it is the one before.
    ! mounted "$loop" || { found=yes; break; }
    losetup --detach "$loop"
    [ -z "$back" ] || rm -f "$system"
  done
  # What an earlier "back" kept.
  if [ -z "$found" ] && [ -f "$keep/system" ]; then open "$keep/system" && mounted "$loop" && found=yes; fi
  if [ -z "$found" ]; then
    going=false
    [ ! -e "$work/lock" ] || (exec 9< "$work/lock"; flock -sn 9) || going=true
    only_now $going
  fi
fi
for one in dev proc sys run; do mount --rbind "/$one" "$root/$one"; done
mount -t tmpfs tmpfs "$root/tmp"
mount -t tmpfs tmpfs "$root/var"
# Or systemd's programs do nothing in there, such as waiting for udev.
ok=0
chroot "$root" /usr/bin/env -i PATH=/usr/bin LANG=C.UTF-8 SYSTEMD_IGNORE_CHROOT=1 /usr/lib/crumpet-os/installer < <(printf '%s\n' "$request") || ok=$?
if [ -n "$back" ]; then
  # It ended before it could say so, or was ended.
  [ $ok = 0 ] || grep -qs '"done"\|"failed"' "$work/now" || say '"failed":"write","detail":"It ended too early."' > /dev/null
  # Finished, and not to be asked again. So nothing needs the copy any more.
  if grep -qs '"done":true' "$work/now" && ! grep -q '"again"' "$work/now"; then rm -f "$keep/system"; rmdir "$keep" 2> /dev/null || true; fi
fi
exit $ok
