#!/bin/bash
# test-sticks.sh IMAGE [TEST...]
# Makes both kinds of stick out of IMAGE, starts a virtual machine from them, and looks at its disks from
# outside. TEST is one or more of: install again two-disks try. With an image built with "test", "try" also
# asks it to erase everything.
#   install     an empty device gets the system, and makes its encrypted place for files when it starts
#   again       a device that was used gets it once more, with nothing left of the files
#   two-disks   nothing is erased when it is not sure which disk is meant
#   try         nothing changes on the disk inside, and there is a report
set -uo pipefail
[ $# -ge 1 ] || { sed -n '2,10s/^# \?//p' "$0"; exit 2; }
tools=$(dirname "$(readlink -f "$0")") image=$(readlink -f "$1"); shift
[ $# -gt 0 ] || set -- install again two-disks try
slower=1; [ -e /dev/kvm ] || slower=6
work=$(mktemp -d "${TMPDIR:-/var/tmp}/crumpet-sticks.XXXXXX")
export CRUMPET_VM=$work/vm MTOOLS_SKIP_CHECK=1
vm() { "$tools/vm.py" "$@"; }
trap 'vm quit 2>/dev/null; [ -n "${KEEP:-}" ] || rm -rf "$work"' EXIT
failed=0
ok() { echo "ok    $1"; }
bad() { echo "FAIL  $1"; failed=1; }
check() { local what=$1; shift; if "$@"; then ok "$what"; else bad "$what"; fi; }
wait_for() { local end=$((SECONDS + $1 * slower)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 5; done; }

# from_stick STICK DISK...: starts a fresh copy of a stick, with these disks inside.
from_stick() {
  local stick=$1 disk n=0 more=; shift
  for disk; do more+=" -drive if=none,id=in$n,format=raw,file=$disk,cache=unsafe -device nvme,serial=in$n,drive=in$n"; n=$((n + 1)); done
  rm -rf "$CRUMPET_VM"
  CRUMPET_DISK=usb-storage,removable=on,bootindex=1 CRUMPET_QEMU=$more vm start "$stick" 1280 720
}
# As it would start by itself, with the stick out.
from_disk() {
  rm -rf "$CRUMPET_VM/disk.raw"; ln "$1" "$CRUMPET_VM/disk.raw"
  CRUMPET_DISK=nvme,serial=in0 vm again 1280 720
}
is_off() { ! pgrep -f "$CRUMPET_VM/disk.raw" > /dev/null; }
pull() { vm quit; wait_for 10 is_off; }
starts_at() { sfdisk --json "$1" | jq -r --arg t "$2" 'first(.partitiontable.partitions[] | select(.type == $t or .name == $t) | .start) * 512'; }
esp=C12A7328-F81F-11D2-BA4B-00A0C93EC93B
on_stick() { mtype -i "$CRUMPET_VM/disk.raw@@$(starts_at "$CRUMPET_VM/disk.raw" $esp)" "::/$1" 2>/dev/null; }
says() { on_stick "$1" | grep -q -- "$2"; }
names() { sfdisk --json "$1" | jq -r '[.partitiontable.partitions[] | .name] | join(" ")'; }
has_files() { [[ " $(names "$1") " == *" crumpet-data "* ]]; }
# What LUKS calls this one encrypted partition. A new one has a new key.
place() { local at; at=$(starts_at "$1" crumpet-data) && dd if="$1" iflag=skip_bytes,count_bytes skip="$at" count=4096 status=none | tail -c +169 | head -c 36; }
empty() { [ "$(tr -d '\0' < "$1" | head -c 1 | wc -c)" = 0 ]; }

sticks() { # The kinds that are needed.
  [ -e "$work/install.raw" ] || "$tools/install-stick.sh" "$image" "$work/install.raw" --batch --memory 2 --disk 30 > /dev/null || exit 1
}
install() {
  sticks; [ -e "$work/box" ] || truncate -s 32G "$work/box"
  from_stick "$work/install.raw" "$work/box"
  check "$1: it switches itself off" wait_for 1200 is_off
  check "$1: the list says that it is done" says boxes.csv ",done,"
  on_stick boxes.csv | tail -n 1
  check "$1: only the system is on the disk" [ "$(names "$work/box" | wc -w)" = 2 ]
  from_disk "$work/box"
  check "$1: it starts by itself, and makes a place for files" wait_for 300 has_files "$work/box"
  sleep $((90 * slower)); vm shot "$work/$1.png"; pull
  place "$work/box" > "$work/$1.place"; echo "      its place for files is $(cat "$work/$1.place")"
  check "$1: that is encrypted" grep -qE '^[0-9a-f-]{36}$' "$work/$1.place"
}

for test; do
  case $test in
    install) rm -f "$work/box"; install install ;;
    again)
      [ -e "$work/install.place" ] || { rm -f "$work/box"; install install; }
      install again
      check "again: the place for files is another one" [ "$(cat "$work/again.place")" != "$(cat "$work/install.place")" ] ;;
    two-disks)
      sticks; truncate -s 32G "$work/one" "$work/two"
      from_stick "$work/install.raw" "$work/one" "$work/two"
      check "two disks: it stops" wait_for 300 says boxes.csv ",stopped,"
      on_stick boxes.csv | tail -n 1
      vm shot "$work/two-disks.png"; pull
      check "two disks: nothing is written to the first" empty "$work/one"
      check "two disks: nor to the second" empty "$work/two" ;;
    try)
      "$tools/try-stick.sh" "$image" "$work/try.raw" > /dev/null || exit 1
      # One that was used, if there is one: a stick could take its files for its own.
      [ -e "$work/box" ] || { truncate -s 32G "$work/box"; mkfs.ext4 -q "$work/box"; }
      before=$(sha256sum < "$work/box")
      from_stick "$work/try.raw" "$work/box"
      check "try: there is a report" wait_for 600 says crumpet-report.txt "^== Firmware"
      if [[ $image == *-test.raw ]]; then
        vm sh "crumpet-os-reset --erase-everything; echo 3 > /proc/sys/vm/drop_caches; dd if=/dev/zero of=/dev/nvme0n1 bs=1M count=1"
        check "try: it can be written to by nobody" [ "$(vm sh 'blockdev --getro /dev/nvme0n1')" = 1 ]
        check "try: nothing asks the firmware to erase" vm sh '! ls /sys/firmware/efi/efivars | grep -qi FactoryReset'
        vm sh "systemctl --failed --no-legend --plain; systemctl list-jobs --no-legend"
      fi
      sleep $((60 * slower)); vm shot "$work/try.png"
      on_stick crumpet-report.txt | sed 's/^/      /'
      pull
      check "try: nothing changed on the disk inside" [ "$(sha256sum < "$work/box")" = "$before" ] ;;
    *) echo "What is $test?" >&2; exit 2 ;;
  esac
done
[ -z "${KEEP:-}" ] || echo "Pictures and disks are in $work."
exit $failed
