# The lock for turning, beside the clock. Nobody sees it here, as this machine has no sensor: only whether Plasma could load it.
# Plasma goes on without it, and says in the journal what was wrong.
no_turning_errors() {
  local log; log=$(journalctl -qb --no-pager -o cat) && [ -n "$log" ] || return 1
  ! grep "oncrumpet.turning" <<< "$log"
}
check "Plasma has loaded the lock for turning" own_shell io.github.oncrumpet.turning
check "without an error" no_turning_errors
# Where one chooses when the screen turns, and everything else about screens.
as_user --unit=try-screens systemsettings kcm_kscreen
check "System Settings has the page for screens" wait_for 60 has_window "affichage"
sleep $((5 * slower))
# A page that cannot be loaded has the same name. The start of the unit is in the log too, so an empty one is no answer.
screens_log() { journalctl -qb --no-pager _SYSTEMD_USER_UNIT=try-screens.service + USER_UNIT=try-screens.service; }
screens_load() { screens_log | tee /dev/stderr | grep -q . && ! screens_log | grep -q 'kcm_kscreen/.*is not\|Error loading QML'; }
check "and it is not a page of errors" screens_load
echo "CHECK shot screens"; sleep 8
systemctl --machine=crumpet@.host --user stop try-screens
