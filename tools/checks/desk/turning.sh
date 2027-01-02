# The lock for turning, beside the clock. Nobody sees it here, as this machine has no sensor: only whether Plasma could load it.
# Plasma goes on without it, and says in the journal what was wrong.
no_turning_errors() { journalctl -b --no-pager -o cat _COMM=plasmashell | grep "oncrumpet.turning" | tee /dev/stderr | { ! grep -q .; }; }
check "Plasma has loaded the lock for turning" own_shell io.github.oncrumpet.turning
check "without an error" no_turning_errors
# Where one chooses when the screen turns, and everything else about screens.
as_user --unit=try-screens systemsettings kcm_kscreen
check "System Settings has the page for screens" wait_for 60 has_window "affichage"
sleep $((5 * slower)); echo "CHECK shot screens"; sleep 8
systemctl --machine=crumpet@.host --user stop try-screens
