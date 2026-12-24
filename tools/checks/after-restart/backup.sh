# What all/backup.sh put back before the restart. The settings were blue in the backup, then red.
settings_back() { is "$(cat /var/home/crumpet/.config/check-backup/settings)" blue && [ ! -e /var/home/crumpet/.local/share/crumpet-backup/pending.json ]; }
check "settings of apps came back from the backup" settings_back
backup_when() { systemctl --machine=crumpet@.host --user show -P "$2" "$1" | tee /dev/stderr; }
backup_first() { local done; done=$(backup_when crumpet-backup-sign-in.service ExecMainExitTimestampMonotonic) && [ "$done" -gt 0 ] && [ "$done" -le "$(backup_when basic.target ActiveEnterTimestampMonotonic)" ]; }
check "they came before any app could start" backup_first
