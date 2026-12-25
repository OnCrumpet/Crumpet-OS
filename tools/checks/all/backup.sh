# Crumpet Backup. check.py put an empty stick in, called BACKUP. The device backs up to it, loses its
# files and all that Backup knew, as a new device would, and gets them back with nothing but the code.
# Settings of apps are not in it: those stay as they are.
backup() ( set -o pipefail; person --setenv=LC_ALL=C.UTF-8 /usr/lib/crumpet-home/backup-engine "$@" | tee /dev/stderr )
backup_home=/var/home/crumpet
backup_stick() { backup places | jq -er '.places[] | select(.name == "BACKUP").id'; }
backup_cards=$backup_home/.local/share/kpeoplevcard
as_mine() { person sh -c "mkdir -p ~/check-backup ~/.config/check-backup; echo '$1' > ~/check-backup/letter.txt; echo '$2' > ~/.config/check-backup/settings"; }
backup_done() { backup status | jq -e '.now == null and .failed == null and .drives[0].last'; }
backup_code() { [[ $code =~ ^[0-9]{20}$ ]]; }
# All that is put back is in one new folder. The checks run in English.
backup_came() { is "$(cat "$backup_home"/From\ the\ backup\ of\ */"$1")" "$2"; }
backup_letter() { is "$(cat $backup_home/check-backup/letter.txt)" new; }
backup_settings() { is "$(cat $backup_home/.config/check-backup/settings)" red; }
# 1 is "nothing found". Anything else is no answer.
backup_closed() { local said=0; findmnt -S LABEL=BACKUP || said=$?; [ $said = 1 ]; }
check "it is looked every hour whether it is time for a backup" systemctl --machine=crumpet@.host --user is-active crumpet-backup.timer
as_user --unit=try-backup --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-backup
check "Crumpet Backup opens a window" wait_for 60 has_window backup
sleep $((5 * slower))
echo "CHECK shot backup"; sleep 8
systemctl --machine=crumpet@.host --user stop try-backup
as_mine dear blue
person sh -c 'mkdir -p ~/.local/share/kpeoplevcard; echo ann > ~/.local/share/kpeoplevcard/check-backup.vcf'
check "Backup finds the USB stick" wait_for 30 backup_stick
stick=$(backup_stick 2> /dev/null)
code=$(backup set-up "$stick" 2> /dev/null | jq -r .code)
check "it prepares it and gives a code" backup_code
# As the app does it: in the background, and the device stays awake meanwhile.
backup_waits() { backup now 2> /dev/null | jq -e '.error == "no_drive"'; }
check "nothing is saved before the person was asked" backup_waits
check "it keeps what the person chose" backup choose "$stick" <<< '{"without": [], "every": "day"}'
check "a backup starts" backup begin now
check "the backup ends well" wait_for 300 backup_done
check "it lets go of the stick" wait_for 20 backup_closed
rm -rf $backup_home/check-backup $backup_home/.config/check-backup $backup_home/.config/crumpet-backup $backup_cards/check-backup.vcf
as_mine new red
check "another device opens it with the code" backup unlock "$stick" <<< "$code"
newest=$(backup list "$stick" 2> /dev/null | jq -r '.backups[0].id')
check "it puts everything back" backup fetch "$stick" "$newest"
check "a letter is back, in a folder of its own" backup_came check-backup/letter.txt dear
check "a contact is back" backup_came Contacts/check-backup.vcf ann
check "the letter that was there stays" backup_letter
check "settings of apps stay as they are" backup_settings
# The password of a network drive, with the engine's own steps: locked by systemd with a key of this
# device, opened again, and not to be read in between.
backup_locks() {
    person python3 -Ic 'import importlib.machinery, importlib.util
way = importlib.machinery.SourceFileLoader("engine", "/usr/lib/crumpet-home/backup-engine")
engine = importlib.util.module_from_spec(importlib.util.spec_from_loader("engine", way))
way.exec_module(engine)
locked = engine.sealed("encrypt", "check-Backup-1")
assert "check-Backup-1" not in locked and len(locked) > 40, "not locked"
assert engine.sealed("decrypt", locked) == "check-Backup-1", "not the same"
print("locked and opened")'
}
check "the password of a network drive can be kept" backup_locks
check "rclone reaches places on the network" rclone version
check "another computer can be asked for its key" person python3 -Ic 'import ctypes; ctypes.CDLL("libssh.so.4").ssh_new'
check "a QR code can be drawn" qrencode -t SVG -o /dev/null check
rm -rf $backup_home/check-backup $backup_home/.config/check-backup $backup_cards/check-backup.vcf "$backup_home"/From\ the\ backup\ of\ *
