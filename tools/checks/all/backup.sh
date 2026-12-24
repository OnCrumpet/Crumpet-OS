# Crumpet Backup. check.py put an empty stick in, called BACKUP. The device backs up to it, loses its
# files and all that Backup knew, as a new device would, and gets them back with nothing but the code.
# What belongs to apps comes with the restart: see after-restart/backup.sh.
backup() ( set -o pipefail; person --setenv=LC_ALL=C.UTF-8 /usr/lib/crumpet-home/backup-engine "$@" | tee /dev/stderr )
backup_home=/var/home/crumpet
backup_stick() { backup places | jq -er '.places[] | select(.name == "BACKUP").id'; }
as_mine() { person sh -c "mkdir -p ~/check-backup ~/.config/check-backup; echo '$1' > ~/check-backup/letter.txt; echo '$2' > ~/.config/check-backup/settings"; }
backup_done() { backup status | jq -e '.now == null and .failed == null and .drives[0].last'; }
backup_code() { [[ $code =~ ^[0-9]{20}$ ]]; }
backup_network() { is "$(nmcli -s -g 802-11-wireless-security.psk connection show 'check: backup')" not-a-secret; }
backup_letters() { is "$(cat $backup_home/check-backup/*.txt | sort | xargs)" "dear new"; }
backup_waits() { is "$(cat $backup_home/.config/check-backup/settings)" red && backup status | jq -e .restart; }
# 1 is "nothing found". Anything else is no answer.
backup_closed() { local said=0; findmnt -S LABEL=BACKUP || said=$?; [ $said = 1 ]; }
check "it is looked every hour whether it is time for a backup" systemctl --machine=crumpet@.host --user is-active crumpet-backup.timer
as_user --unit=try-backup --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-backup
check "Crumpet Backup opens a window" wait_for 60 has_window backup
sleep $((5 * slower))
echo "CHECK shot backup"; sleep 8
systemctl --machine=crumpet@.host --user stop try-backup
as_mine dear blue
person nmcli connection add type wifi con-name 'check: backup' ifname '*' ssid 'check: backup' wifi-sec.key-mgmt wpa-psk wifi-sec.psk not-a-secret
check "Backup finds the USB stick" wait_for 30 backup_stick
stick=$(backup_stick 2> /dev/null)
code=$(backup set-up "$stick" 2> /dev/null | jq -r .code)
check "it prepares it and gives a code" backup_code
# As the app does it: in the background, and the device stays awake meanwhile.
check "a backup starts" backup begin now
check "the backup ends well" wait_for 300 backup_done
check "it lets go of the stick" wait_for 20 backup_closed
rm -rf $backup_home/check-backup $backup_home/.config/check-backup $backup_home/.config/crumpet-backup
nmcli connection delete 'check: backup'
as_mine new red
check "another device opens it with the code" backup unlock "$stick" <<< "$code"
newest=$(backup list "$stick" 2> /dev/null | jq -r '.backups[0].id')
check "it puts everything back" backup fetch "$stick" "$newest"
check "a letter is back beside the one that was there" backup_letters
check "the Wi-Fi network is back" backup_network
check "settings of apps wait for the restart" backup_waits
nmcli connection delete 'check: backup'
rm -rf $backup_home/check-backup
