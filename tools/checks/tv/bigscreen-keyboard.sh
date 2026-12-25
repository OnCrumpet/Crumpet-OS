# Bigscreen's own buttons and keyboard, after somebody tried Crumpet's own home screen.
as_user --wait crumpet-home-switch bigscreen
check "Plasma Bigscreen comes for its keyboard" wait_for 90 bigscreen_up
# In KWin's list each has the button that it has now first.
bigscreens_buttons() { cat /home/crumpet/.config/kglobalshortcutsrc | tee /dev/stderr | grep -q "^increase_volume=Volume Up,"; }
check "the volume buttons are Bigscreen's again" wait_for 30 bigscreens_buttons
# The first text field that anybody chooses, with no more than a remote. It has to be the first since KWin
# started: from the second on, the keyboard comes without show-keyboard too.
cat > /tmp/field.qml <<'END'
import QtQuick
import QtQuick.Controls
ApplicationWindow { visible: true; visibility: Window.FullScreen; title: "A text field"; TextField { anchors.centerIn: parent; focus: true } }
END
chmod 644 /tmp/field.qml
as_user --unit=try-field qml6 /tmp/field.qml
check "a text field opens" wait_for 60 has_window "a text field"
keyboard_shown() { is "$(bus get-property org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard visible)" "b true"; }
check "the keyboard comes up on the screen for it" wait_for 30 keyboard_shown
echo "CHECK shot keyboard"; sleep 8
systemctl --machine=crumpet@.host --user stop try-field
# Bigscreen's quick settings can switch the keyboard off. The field is chosen then, and nothing comes for it.
keyboard() { bus set-property org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard mode i $1; }
field_chosen() { is "$(bus get-property org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard active)" "b $1"; }
first_field_gone() { wait_for 30 field_chosen false && keyboard 0; }
check "the first field is gone, and the keyboard is switched off" first_field_gone
as_user --unit=try-field qml6 /tmp/field.qml
no_keyboard() { is "$(bus get-property org.kde.KWin /VirtualKeyboard org.kde.kwin.VirtualKeyboard visible)" "b false"; }
stays_away() { wait_for 60 field_chosen true && ! wait_for 5 keyboard_shown && no_keyboard; }
check "it stays away when it is switched off" stays_away
systemctl --machine=crumpet@.host --user stop try-field; keyboard 2
check "Crumpet's own home screen comes after Bigscreen's keyboard" to_own
