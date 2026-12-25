# What install-stick.sh and try-stick.sh have in common. Copies $image to $stick, and leaves in $options
# how to start from it without using any disk of the device: what is changed is kept in memory.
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
options=$(tr -d '\0' < "$work/cmdline" | sed "s/root=[^ ]*/root=PARTUUID=${root,,}/")
options+=" systemd.volatile=state fstab=no systemd.gpt_auto=no"
# Nor does it make the places for a second system and for files, or open such a one.
off="systemd-repart.service crumpet-os-data.service"
# If the device was about to erase itself, that is for its own next start.
off+=" factory-reset-now.target systemd-factory-reset-complete.service"
switch_off() { # Everything in $off
  local unit
  for unit in $off; do
    options+=" systemd.mask=$unit"
    # The small system that starts first has these too, and another word for it.
    case $unit in *tpm2* | *factory-reset*) options+=" rd.systemd.mask=$unit" ;; esac
  done
  # The kernel cuts off what is longer, without a word.
  [ ${#options} -lt 2000 ] || { echo "The options for the kernel are too long." >&2; exit 1; }
}
