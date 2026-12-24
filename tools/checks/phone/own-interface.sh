# Crumpet's own interface for the phone: change over, look at it, and go back to Plasma Mobile.
own_phone() { pgrep -u crumpet -x crumpet-phone && pgrep -u crumpet -x crumpet-keyboar && ! pgrep -u crumpet -x plasmashell; }
locked() { bus call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver GetActive | tee /dev/stderr | grep -q "$1"; }
as_user --wait crumpet-phone-switch crumpet
check "Crumpet's own phone interface starts" wait_for 90 own_phone
# polkit is asked for something that needs a password. Nobody has one, so our program says no at
# once. Without a program to ask, polkit answers something else, and Plasma's would wait.
asks() { LC_ALL=C timeout $((20 * slower)) pkcheck -u --action-id org.freedesktop.policykit.exec --process "$(pgrep -u crumpet -x crumpet-phone)" 2>&1 | tee /dev/stderr | grep -q "^Not authorized"; }
check "Bluetooth starts with the phone" systemctl is-enabled bluetooth.service
check "it is what asks for a PIN" wait_for 30 asks
check "it starts locked" wait_for 30 locked true
# Nobody touches it here, so it goes dark. KDE's telephone wakes it like this for a call.
wake() { bus call org.kde.Solid.PowerManagement /org/kde/Solid/PowerManagement org.kde.Solid.PowerManagement wakeup; }
dark() { as_user --pipe --wait --setenv=LC_ALL=C kscreen-doctor --dpms show 2>&1 | tee /dev/stderr | grep -q "$1"; }
check "it goes dark when nobody uses it" wait_for 60 dark ": off"
check "a call can wake it" wake
check "it is awake" wait_for 10 dark ": on"
wake # Again, as it goes dark after half a minute and a slow machine may need that long.
echo "CHECK shot own-lock"; sleep 8
loginctl unlock-sessions
check "it can be unlocked" wait_for 30 locked false
sleep $((5 * slower))
echo "CHECK shot own-home"; sleep 8
in_shapes own-home
as_user --unit=try-own crumpet-market
check "Crumpet Market opens a window from it" wait_for 90 has_window market
sleep $((12 * slower))
echo "CHECK shot own-market"; sleep 8
# KDE's telephone in our interface, with what calls.sh has for it. First over an open app, then
# locked with the screen dark: nothing of Plasma is here to light it.
echo "CHECK modem ring $someone"
check "the phone rings in it" wait_for 30 calls "(ringing-in)"
sleep $((4 * slower))
echo "CHECK shot own-ringing"; sleep 8
echo "CHECK differ own-market own-ringing"
echo "CHECK modem hangup"
check "it stops when they give up" wait_for 30 no_calls
loginctl lock-sessions
check "it is locked again" wait_for 30 locked true
check "it goes dark again" wait_for 60 dark ": off"
echo "CHECK modem ring $someone"
check "the phone rings while it is dark" wait_for 30 calls "(ringing-in)"
check "the call lights the screen" wait_for 20 dark ": on"
sleep $((4 * slower))
echo "CHECK shot own-ringing-locked"; sleep 8
echo "CHECK differ own-lock own-ringing-locked"
check "the call can be taken" app CallUtils accept ss "$(modem)" "$(this_call "(ringing-in)")"
echo "CHECK modem-did answers $someone"
echo "CHECK modem hangup"
check "the call ends when they hang up" wait_for 30 no_calls
loginctl unlock-sessions
check "it can be unlocked after a call" wait_for 30 locked false
check "Crumpet's own phone interface is still running" own_phone
as_user --wait crumpet-phone-switch plasma
check "Plasma Mobile comes back" wait_for 90 shell_up
sleep $((20 * slower))
echo "CHECK shot home-again"; sleep 8
