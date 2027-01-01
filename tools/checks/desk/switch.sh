# "Restart into another system" among the apps. tools/test-updates.sh tries the restart itself.
# Only up to the first letter with an accent: busctl writes those as numbers.
switch_window() { has_window "another system" || has_window "anderen System" || has_window "autre syst"; }
as_user --unit=try-switch /usr/lib/crumpet-os/switch-window
check "the window for restarting into another system opens" wait_for 60 switch_window
systemctl --machine=crumpet@.host --user stop try-switch
