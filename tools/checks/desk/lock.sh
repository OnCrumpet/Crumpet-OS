# The lock screen, with and without a password. What is kept, and how, is the same as on a phone (all/pin.sh).
lock_pass() { as_user --pipe --wait crumpet-os-protect lock-screen "${@:2}" < <(printf "$1"); }
starts_locked() { person sh -c '. /etc/xdg/plasma-workspace/env/crumpet-lock.sh; kreadconfig6 --file kscreenlockerrc --group Daemon --key LockOnStart'; }
check "without a password a start is not locked" is "$(starts_locked)" false
check "and this one is not" lock_is false
lock_now() { loginctl lock-sessions; wait_for 30 lock_is true && sleep $((8 * slower)); }
check "the screen locks" lock_now
echo "CHECK shot lock-open"; sleep 8
type_on_lock
check "without a password a button opens it" wait_for 30 lock_is false
check "a password can be chosen" lock_pass 'let me in\n' choose ask
check "a start is then locked" is "$(starts_locked)" true
check "the page for it is in System Settings" test -e /usr/lib/qt6/plugins/plasma/kcms/systemsettings/kcm_crumpet_lock.so
as_user --unit=try-lock-page systemsettings kcm_crumpet_lock
check "it opens, in the language of the computer" wait_for 60 has_window verrouillage
sleep $((8 * slower))
# A page that cannot be loaded has the same name, and says why in the journal. So does the start of the unit,
# without which an empty answer would say nothing.
page_log() { journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-lock-page.service + USER_UNIT=try-lock-page.service; }
page_loads() { page_log | tee /dev/stderr | grep -q . && ! page_log | grep -q 'kcm_crumpet_lock/.*\.qml\|Error loading QML'; }
check "and is not a page of errors" page_loads
echo "CHECK shot lock-page"; sleep 8
systemctl --machine=crumpet@.host --user stop try-lock-page
check "the screen locks with a password" lock_now
type_on_lock w r o n g
# The system counts it once it was asked, which is when "still locked" means something.
was_wrong() { grep -q '^[1-9]' /var/lib/crumpet-os/lock-screen/wrong; }
check "a wrong one gets there" wait_for 30 was_wrong
sleep $((5 * slower))
check "and does not open it" lock_is true
echo "CHECK shot lock-wrong"; sleep 8
type_on_lock l e t spc m e spc i n
check "the right one does" wait_for 60 lock_is false
# It stays: the restart comes back to it (after_restart_locked in check-inside.sh).
