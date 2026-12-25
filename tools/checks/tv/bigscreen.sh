# Bigscreen's own buttons and keyboard, after somebody tried Crumpet's own home screen.
# In KWin's list each has the button that it has now first.
bigscreens_buttons() { cat /home/crumpet/.config/kglobalshortcutsrc | tee /dev/stderr | grep -q "^increase_volume=Volume Up,"; }
check "the volume buttons are Bigscreen's again" wait_for 30 bigscreens_buttons
# Only the first of them is KDE's. The other makes it come up the first time.
keyboard_ready() { pgrep -u crumpet -x plasma-keyboard && systemctl --machine=crumpet@.host --user is-active crumpet-os-keyboard; }
check "a keyboard is ready to come up on the screen" wait_for 60 keyboard_ready
