# What install-stick.sh and try-stick.sh have in common. Copies $image to $stick, and has what it takes
# to start from it without using any disk of the device: what is changed is kept in memory.
[ ! -b "$stick" ] || { echo "Give a file, and write that to the stick." >&2; exit 2; }
case $image in *.xz) xz -T0 -dc "$image" > "$stick" ;; *) cp --sparse=always "$image" "$stick" ;; esac

work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
# The system is found by its number. A device that got its own system by copying the image to its disk has
# the same numbers and names, and one of the two would be started by chance. So the stick gets others.
new_id() { cat /proc/sys/kernel/random/uuid; }
sfdisk --quiet --disk-id "$stick" "$(new_id)"
sfdisk --json "$stick" > "$work/parts"
while read -r number type; do
  sfdisk --quiet --part-uuid "$stick" "$number" "$(new_id)"
  [ "$type" != 4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 ] || sfdisk --quiet --part-label "$stick" "$number" crumpet-stick
done < <(jq -r '.partitiontable.partitions[] | "\(.node | capture("(?<n>[0-9]+)$").n) \(.type)"' "$work/parts")
sfdisk --json "$stick" > "$work/parts"
part() { jq -r ".partitiontable.partitions[] | select(.type == \"$1\") | .$2" "$work/parts"; }
start=$(($(part C12A7328-F81F-11D2-BA4B-00A0C93EC93B start) * 512))
root=$(part 4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709 uuid)
export MTOOLS_SKIP_CHECK=1
kernel=$(mdir -b -i "$stick@@$start" ::/EFI/Linux | grep -o 'crumpet-os_.*\.efi')
mcopy -i "$stick@@$start" "::/EFI/Linux/$kernel" "$work/kernel.efi"
objcopy -O binary --only-section=.cmdline --set-section-flags .cmdline=alloc "$work/kernel.efi" "$work/cmdline"
own=$(tr -d '\0' < "$work/cmdline" | sed "s/root=[^ ]*/root=PARTUUID=${root,,}/")
own+=" systemd.volatile=state fstab=no systemd.gpt_auto=no"
# Nor does it make the places for a second system and for files, or open such a one. If the device was about to
# erase itself, that is for its own next start.
never="systemd-repart.service crumpet-os-data.service factory-reset-now.target systemd-factory-reset-complete.service"
# What would leave something behind in the device: erasing and the random seed in its firmware, keys in its
# security chip, and the time in its clock, which Windows keeps in another way.
try_never="crumpet-os-reset.service factory-reset.target systemd-boot-random-seed.service systemd-timesyncd.service
  systemd-tpm2-setup-early.service systemd-tpm2-setup.service"
# What makes no sense on a stick. The repair screen would take a slow one for a broken system.
try_never+=" crumpet-os-starts.service crumpet-os-home.service crumpet-os-quiet.timer
  crumpet-os-room.service crumpet-os-room.timer"

# With Secure Boot on, what the menu says to start with does not count, and the stick would start as if it were a device
# that Crumpet OS is installed on. So it has no shim, and a device with Secure Boot on does not start it at all.
for first in EFI/BOOT/BOOTX64.EFI EFI/systemd/systemd-bootx64.efi; do
  if mdir -b -i "$stick@@$start" "::/${first%/*}/grubx64.efi" > /dev/null 2>&1; then
    mdel -i "$stick@@$start" "::/$first" "::/${first%/*}/mmx64.efi"
    mren -i "$stick@@$start" "::/${first%/*}/grubx64.efi" "::/$first"
  fi
done

# Moved to where it is not found by itself. Started in the ordinary way, it would make a data
# partition, and might take one that a disk inside has under the same name.
mmove -i "$stick@@$start" "::/EFI/Linux/$kernel" ::/crumpet-stick.efi
mmd -D s -i "$stick@@$start" ::/loader ::/loader/entries 2>/dev/null || true

# way NAME TITLE OPTIONS [UNIT...]: one way to start from the stick, without those units.
way() {
  local name=$1 title=$2 options="$own $3" unit; shift 3
  for unit in $never "$@"; do
    options+=" systemd.mask=$unit"
    # The small system that starts first has these too, and another word for it.
    case $unit in *tpm2* | *factory-reset*) options+=" rd.systemd.mask=$unit" ;; esac
  done
  # The kernel cuts off what is longer, without a word.
  [ ${#options} -lt 2000 ] || { echo "The options for the kernel are too long." >&2; exit 1; }
  printf 'title %s\nefi /crumpet-stick.efi\noptions %s\n' "$title" "$options" > "$work/entry"
  mcopy -o -i "$stick@@$start" "$work/entry" "::/loader/entries/$name.conf"
}
way_to_try() { way crumpet-try "Try Crumpet OS without changing this device" crumpet.try $try_never; }
# first NAME SECONDS: the way that is taken by itself, and how long the others are on offer before.
first() {
  printf 'default %s.conf\ntimeout %s\nauto-entries no\neditor no\n' "$1" "$2" > "$work/loader"
  mcopy -o -i "$stick@@$start" "$work/loader" ::/loader/loader.conf
}
