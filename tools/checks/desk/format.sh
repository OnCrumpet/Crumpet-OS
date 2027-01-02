# "Format a stick or memory card" with a pretend stick in a real USB port. Another stick, BACKUP, is there all along.
format_list() { person /usr/lib/crumpet-desk/format-stick list | tee /dev/stderr; }
format_has() { format_list | jq -e --arg label "$1" 'any(.[]; [.parts[].label] == [$label])' > /dev/null; }
format_lacks() { format_has BACKUP && ! format_has "$1"; } # BACKUP tells that it could look.
format_id() { format_list 2> /dev/null | jq -r --arg label "$1" '.[] | select([.parts[].label] == [$label]).id'; }
format_as() { person /usr/lib/crumpet-desk/format-stick format "$(format_id "$1")" "$2" "$3"; }
format_is() { is "$(lsblk -nro FSTYPE,PARTTYPE "/dev/disk/by-label/$1")" "$2"; }
usb plug stick exfat.img
check "a stick can be formatted" wait_for 30 format_has EXFAT
# The same words as in the file that Plasma reads.
format_offers() {
  local asks; asks=$(sed -n 's/^X-KDE-Solid-Predicate=//p' /usr/share/solid/actions/crumpet-format-stick.desktop) && [ -n "$asks" ] || return 1
  person solid-hardware6 query "$asks" | tee /dev/stderr | grep -q "$(basename "$(realpath /dev/disk/by-label/EXFAT)")"
}
check "Plasma offers it when one is plugged in" format_offers
# Wherever it runs from, the system's own disk is not among them.
format_system=$(lsblk -nsro NAME,TYPE "$(findmnt -nvo SOURCE /var)" | awk '$2 == "disk" { print $1; exit }')
format_not_system() { [ -n "$format_system" ] && format_has BACKUP && format_list | jq -e --arg disk "$format_system:" 'all(.[]; .id | startswith($disk) | not)' > /dev/null; }
check "the disk of the system cannot" format_not_system
mkdir -p /run/format-check; mount /dev/disk/by-label/EXFAT /run/format-check
check "nor one that the system uses" format_lacks EXFAT
umount /run/format-check
as_user --unit=try-format crumpet-format "$(realpath /dev/disk/by-label/EXFAT)"
format_window() { has_window "Format a stick" || has_window "Stick oder" || has_window "Formater une cl"; }
check "its window opens" wait_for 60 format_window
sleep $((6 * slower)); echo "CHECK shot format"; sleep 8
systemctl --machine=crumpet@.host --user stop try-format
check "it is formatted for old devices" format_as EXFAT fat CHECKED
check "and that is what is on it" wait_for 20 format_is CHECKED "vfat 0xc"
check "then for Linux" format_as CHECKED ext4 CHECKED
check "and that is on it" wait_for 20 format_is CHECKED "ext4 0x83"
format_write() { person udisksctl mount -b /dev/disk/by-label/CHECKED && person sh -c 'echo hello > /run/media/crumpet/CHECKED/file && grep hello /run/media/crumpet/CHECKED/file'; }
check "the person can write to it" format_write
# While a program still works in there, nothing is erased.
as_user --unit=try-format-open --working-directory=/run/media/crumpet/CHECKED sleep 600
format_refused() { local said; said=$("${@:2}"); is "$? $said" "1 $1"; }
check "it is left alone while something on it is open" wait_for 10 format_refused busy format_as CHECKED exfat EXFAT
check "and the file is still there" person grep hello /run/media/crumpet/CHECKED/file
systemctl --machine=crumpet@.host --user stop try-format-open
check "a drive that is not there is refused" format_refused gone person /usr/lib/crumpet-desk/format-stick format none:0 exfat EXFAT
check "and then for everything, although it was open" format_as CHECKED exfat EXFAT
check "which makes an empty one" wait_for 20 format_is EXFAT "exfat 0x7"
usb unplug stick
check "nobody can format it once it was pulled out" wait_for 20 format_lacks EXFAT
