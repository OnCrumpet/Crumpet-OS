#!/bin/bash
# test-sticks.sh IMAGE [TEST...]
# Makes both kinds of stick out of IMAGE, starts a virtual machine from them, and looks at its disks from
# outside. TEST is one or more of the names below. With an image built with "test" it also looks inside.
#   screens   someone who only ever presses OK gets the system on an empty device
#   beside    and next to another system where there is room, with nothing of that changed
#   install   from a --batch stick, an empty device gets the system, and makes its encrypted place for files when it starts
#   again     a device that was used gets it once more, with nothing left of the files
#   copied    so does one whose system is a plain copy of the same image
#   cut       the plug is pulled while it writes, and then it is done again
#   refuse    nothing is erased with two disks, or less memory than asked for
#   try       nothing changes on the disk inside, and there is a report
# The first two use $STICK instead of making one, if it is set. Pictures go to $PICTURES as well, if that is set.
# Not tried here: the question that a stick without --batch asks, --needs, a disk that keeps something else
# than was written, a second disk that shows up late, disks in a RAID, the security chip, the clock, and
# a device that was about to erase itself.
set -uo pipefail
[ $# -ge 1 ] || { sed -n '2,17s/^# \?//p' "$0"; exit 2; }
tools=$(dirname "$(readlink -f "$0")") image=$(readlink -f "$1"); shift
[[ $image != *.xz ]] || { echo "Unpack it first." >&2; exit 2; }
[ $# -gt 0 ] || set -- screens beside install again copied cut refuse try
slower=1; [ -e /dev/kvm ] || slower=6
work=$(mktemp -d "${TMPDIR:-/var/tmp}/crumpet-sticks.XXXXXX")
export CRUMPET_VM=$work/vm MTOOLS_SKIP_CHECK=1
vm() { "$tools/vm.py" "$@"; }
trap 'vm quit 2>/dev/null; [ -n "${KEEP:-}" ] || rm -rf "$work"' EXIT
inside=no; [[ $image != *-test.raw ]] || inside=yes
failed=0 last= # What the box was installed with
ok() { echo "ok    $1"; }
bad() { echo "FAIL  $1"; failed=1; }
check() { local what=$1; shift; if "$@"; then ok "$what"; else bad "$what"; fi; }
wait_for() { local end=$((SECONDS + $1 * slower)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 5; done; }

# from_stick STICK DISK...: starts a fresh copy of a stick, with these disks inside.
from_stick() {
  local stick=$1 disk n=0 more=${MORE:-}; shift
  for disk; do more+=" -drive if=none,id=in$n,format=raw,file=$disk,cache=unsafe -device nvme,serial=in$n,drive=in$n"; n=$((n + 1)); done
  rm -rf "$CRUMPET_VM"
  CRUMPET_DISK=usb-storage,removable=on,bootindex=1 CRUMPET_QEMU=$more vm start "$stick" 1280 720
}
# As it would start by itself, with the stick out.
from_disk() { # DISK
  rm -rf "$CRUMPET_VM/disk.raw"; ln "$1" "$CRUMPET_VM/disk.raw"
  CRUMPET_DISK=nvme,serial=in0 CRUMPET_QEMU=$(look_inside) vm again 1280 720
}
# An image for people lets nobody in. This is handed over from outside, as in check.py, and says what it sees.
look_inside() {
  local name more="-chardev file,id=told,path=$work/told -device virtserialport,chardev=told,name=crumpet.told"
  : > "$work/told"
  hand_over() { # NAME, and what is in it
    printf 'io.systemd.credential.binary:%s=%s' "$1" "$(base64 -w0)" > "$work/hand-over.$1"
    more+=" -smbios type=11,path=$work/hand-over.$1"
  }
  hand_over systemd.unit-dropin.graphical.target <<'U'
[Unit]
Wants=crumpet-told.service
U
  hand_over systemd.extra-unit.crumpet-told.service <<'U'
[Unit]
ConditionPathExists=!/etc/initrd-release
DefaultDependencies=no
After=basic.target
[Service]
ImportCredential=crumpet.told
StandardOutput=file:/dev/virtio-ports/crumpet.told
ExecStart=/bin/bash %d/crumpet.told
U
  hand_over crumpet.told <<'U'
all=/sys/firmware/efi/efivars id=8be4df61-93ca-11d2-aa0d-00e098032b8c
entry=$(od -An -tu2 -j4 -N2 $all/BootCurrent-$id | tr -d ' ')
echo "entry $(tail -c +11 "$all/Boot$(printf %04X "$entry")-$id" | tr -d '\0' | head -c 18)"
echo "type $(lsblk -no PARTTYPE "$(findmnt -no SOURCE /)")"
echo "start files $(findmnt -no PARTUUID "$(bootctl --print-boot-path)" | tail -n 1) $(ls "$(bootctl --print-boot-path)/EFI/Linux")"
until [ -e /run/user/1000/crumpet-setup-shown ]; do sleep 1; done
echo "the first setup is there"
cat /var/lib/crumpet-os/from-installer
U
  echo "$more"
}
told() { grep -qx -- "$1" "$work/told"; }
is_off() { ! pgrep -f "$CRUMPET_VM/disk.raw" > /dev/null; }
pull() { vm quit; wait_for 10 is_off; }
starts_at() { sfdisk --json "$1" 2>/dev/null | jq -r --arg t "$2" 'first(.partitiontable.partitions[] | select(.type == $t or .name == $t) | .start) * 512'; }
esp=C12A7328-F81F-11D2-BA4B-00A0C93EC93B
on_stick() { mtype -i "$CRUMPET_VM/disk.raw@@$(starts_at "$CRUMPET_VM/disk.raw" $esp)" "::/$1" 2>/dev/null; }
says() { on_stick "$1" | grep -q -- "$2"; }
names() { sfdisk --json "$1" 2>/dev/null | jq -r '[.partitiontable.partitions[] | .name] | join(" ")'; }
has_files() { [[ " $(names "$1") " == *" crumpet-data "* ]]; }
# What LUKS calls this one encrypted partition. A new one has a new key.
place() { local at; at=$(starts_at "$1" crumpet-data) && dd if="$1" iflag=skip_bytes,count_bytes skip="$at" count=4096 status=none | tail -c +169 | head -c 36; }
empty() { [ "$(tr -d '\0' < "$1" | head -c 1 | wc -c)" = 0 ]; }

# With the same numbers or names as a disk inside, it is chance which of the two is started.
own_numbers() { # STICK
  local ids; ids() { sfdisk --json "$1" 2>/dev/null | jq -r '.partitiontable | .id, (.partitions[] | .uuid, select(.name | startswith("crumpet-os_")).name)'; }
  [ "$(ids "$image" | wc -l)" = 4 ] && [ "$(ids "$1" | wc -l)" = 3 ] && [ -z "$(comm -12 <(ids "$image" | sort) <(ids "$1" | sort))" ]
}
sticks() { # The kinds that are needed.
  [ ! -e "$work/install.raw" ] || return 0
  "$tools/install-stick.sh" "$image" "$work/install.raw" --batch --memory 2 --disk 30 > /dev/null || exit 1
  check "the install stick has numbers and a name of its own" own_numbers "$work/install.raw"
}
# OK, every few seconds until the device starts again by itself. Nothing says from outside which page is there,
# and a press too many on a page that is at work does nothing.
only_ok() { # WHAT IT IS CALLED
  local end=$((SECONDS + 1200 * slower)) n=0
  while ! is_off && [ $SECONDS -lt $end ]; do
    sleep 4; n=$((n + 1)); vm shot "$work/$1-$(printf %03d $n).png" 2>/dev/null; vm key ret 2>/dev/null
  done
  is_off
}
by_hand() { # WHAT IT IS CALLED
  if [ -z "${STICK:-}" ]; then
    STICK=$work/screens.raw; "$tools/install-stick.sh" "$image" "$STICK" > /dev/null || exit 1
  fi
  check "$1: the stick has numbers and a name of its own" own_numbers "$STICK"
  MORE=-no-reboot from_stick "$STICK" "$work/box"
  check "$1: it starts again when it is done" only_ok "$1"
  is_off || pull
  from_disk "$work/box"
  check "$1: the system starts from the disk, and makes a place for files" wait_for 300 has_files "$work/box"
  if [ $inside = yes ]; then
    check "$1: the home screen comes up" wait_for 300 vm sh "timeout 90 /usr/lib/crumpet-os/home-is-up"
  else
    check "$1: the first setup comes up" wait_for 300 told "the first setup is there"
    check "$1:   and knows the language from the installer" told language=en
    check "$1: the firmware started the entry that the installer made" told "entry Linux Boot Manager"
    # An update puts its own there. Ours come right before the system.
    ours=$(sfdisk --json "$work/box" | jq -r '.partitiontable.partitions | (map(.name // "" | startswith("crumpet-os_")) | index(true)) as $n | "\(.[$n - 1].uuid | ascii_downcase) \(.[$n].name).efi"')
    check "$1: an update would find the start files" told "start files $ours"
    check "$1: its partition has the type that updates look for" told "type 4f68bce3-e8cd-4db1-96e7-fbcaf984b709"
  fi
  vm shot "$work/$1-after.png"; pull
  [ -z "${PICTURES:-}" ] || { mkdir -p "$PICTURES"; cp "$work/$1"-*.png "$PICTURES/"; }
}
# A device with Windows' partitions and a Linux, each full of what has to stay.
others() {
  last=; rm -f "$work/box"; truncate -s 64G "$work/box"
  printf '%s\n' "label: gpt" "size=100M, type=$esp, name=\"EFI system partition\"" "size=16M, type=E3C9E316-0B5C-4DB8-817D-F92DF00215AE" \
    "size=300M, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7, name=\"Basic data partition\"" \
    "size=300M, type=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709, name=other" "size=100M, type=4D21B016-B534-45C2-A9FB-5C16E091FD2D, name=other-var" | sfdisk -q "$work/box" || exit 1
  head -c 816M /dev/urandom | dd of="$work/box" bs=1M seek=1 conv=notrunc status=none
}
theirs() { sfdisk --json "$work/box" | jq -c '.partitiontable | .id, .partitions[:5]'; dd if="$work/box" bs=1M skip=1 count=816 status=none | sha256sum; }
box() { last=; rm -f "$work/box"; truncate -s 32G "$work/box"; }
copied() { last=; rm -f "$work/box"; cp --sparse=always "$image" "$work/box"; truncate -s 32G "$work/box"; }
install() { # WHAT IT IS CALLED
  sticks
  from_stick "$work/install.raw" "$work/box"
  check "$1: it switches itself off" wait_for 1200 is_off
  check "$1: the list says that it is done" says boxes.csv ",done,"
  on_stick boxes.csv | tail -n 1
  check "$1: only the system is on the disk" [ "$(names "$work/box" | wc -w)" = 2 ]
  is_off || pull # Never two machines on one disk.
  from_disk "$work/box"
  check "$1: it starts by itself, and makes a place for files" wait_for 300 has_files "$work/box"
  if [ $inside = yes ]; then
    check "$1: files go there" wait_for 120 vm sh '[ "$(findmnt -no SOURCE /var)" = /dev/mapper/crumpet-data ]'
    # Images built with "test" have no first setup.
    check "$1: the home screen comes up" wait_for 300 vm sh "timeout 90 /usr/lib/crumpet-os/home-is-up"
  else
    echo "      Not looked at inside, as that needs an image built with \"test\": see the picture."
  fi
  sleep $((60 * slower)) # For the picture only. Nothing depends on it.
  vm shot "$work/$1.png"; pull
  last=$1; place "$work/box" > "$work/$1.place"; echo "      its place for files is $(cat "$work/$1.place")"
  check "$1: that is encrypted" grep -qE '^[0-9a-f-]{36}$' "$work/$1.place"
}

for test; do
  case $test in
    screens) box; by_hand screens ;;
    beside)
      others; before=$(theirs); by_hand beside
      check "beside: nothing of the others changed" [ "$(theirs)" = "$before" ] ;;
    install) box; install install ;;
    again)
      [ "$last" = install ] || { box; install install; }
      install again
      check "again: the place for files is another one" [ "$(cat "$work/again.place")" != "$(cat "$work/install.place")" ] ;;
    copied) copied; install copied ;;
    cut)
      sticks; box; from_stick "$work/install.raw" "$work/box"
      # In the middle of the 6 GB.
      half() { [ "$(du -m "$work/box" | cut -f1)" -gt 1500 ]; }
      check "cut: it writes" wait_for 600 half
      pull
      check "cut: the stick can be read" says crumpet-install.conf ask=no # Or the next line proves nothing.
      check "cut: it was not done yet" eval '! says boxes.csv ,done,'
      install cut ;;
    refuse)
      sticks; box
      "$tools/install-stick.sh" "$image" "$work/large.raw" --batch --memory 64 > /dev/null || exit 1
      from_stick "$work/large.raw" "$work/box"
      check "too little memory: it stops" wait_for 300 says boxes.csv ",stopped,.*Not enough memory"
      pull; rm "$work/large.raw"
      check "too little memory: nothing is written" empty "$work/box"
      truncate -s 32G "$work/one" "$work/two"
      from_stick "$work/install.raw" "$work/one" "$work/two"
      check "two disks: it stops" wait_for 300 says boxes.csv ",stopped,.*more than one disk"
      on_stick boxes.csv | tail -n 1
      vm shot "$work/refuse.png"; pull
      check "two disks: nothing is written to the first" empty "$work/one"
      check "two disks: nor to the second" empty "$work/two" ;;
    try)
      "$tools/try-stick.sh" "$image" "$work/try.raw" > /dev/null || exit 1
      check "try: the stick has numbers and a name of its own" own_numbers "$work/try.raw"
      # The same system again, which it could take for its own.
      copied
      before=$(sha256sum < "$work/box")
      from_stick "$work/try.raw" "$work/box"
      check "try: there is a report" wait_for 600 says crumpet-report.txt "^== Firmware"
      if [ $inside = yes ]; then
        check "try: the system is that of the stick" vm sh '[[ "$(findmnt -no SOURCE /)" == /dev/sd* ]]'
        vm sh "crumpet-os-reset --erase-everything; echo 3 > /proc/sys/vm/drop_caches; dd if=/dev/zero of=/dev/nvme0n1 bs=1M count=1"
        check "try: it can be written to by nobody" [ "$(vm sh 'blockdev --getro /dev/nvme0n1')" = 1 ]
        check "try: nothing asks the firmware to erase" vm sh 'list=$(ls /sys/firmware/efi/efivars) && grep -q ^Boot <<< "$list" && ! grep -qi FactoryReset <<< "$list"'
        vm sh "systemctl --failed --no-legend --plain; systemctl list-jobs --no-legend"
      else
        echo "      Not tried to write to the disk, as that needs an image built with \"test\"."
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
