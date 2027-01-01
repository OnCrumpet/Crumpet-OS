# "Restart into another system" among the apps. tools/test-updates.sh tries the restart itself.
switch_window() { has_window "another system" || has_window "anderen System" || has_window "autre système"; }
as_user --unit=try-switch /usr/lib/crumpet-os/switch-window
check "the window for restarting into another system opens" wait_for 60 switch_window
systemctl --machine=crumpet@.host --user stop try-switch
