# Crumpet's own interface for the phone: change over, look at it, and go back to Plasma Mobile.
own_phone() { pgrep -u crumpet -x crumpet-phone && pgrep -u crumpet -x crumpet-keyboar && ! pgrep -u crumpet -x plasmashell; }
locked() { bus call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver GetActive | tee /dev/stderr | grep -q "$1"; }
as_user --wait crumpet-phone-switch crumpet
check "Crumpet's own phone interface starts" wait_for 90 own_phone
# polkit is asked for something that needs a password. Nobody has one, so our program says no at
# once. Without a program to ask, polkit answers something else, and Plasma's would wait.
asks() { LC_ALL=C timeout $((20 * slower)) pkcheck -u --action-id org.freedesktop.policykit.exec --process "$(pgrep -u crumpet -x crumpet-phone)" 2>&1 | tee /dev/stderr | grep -q "^Not authorized"; }
check "the keyboard finds its emoji" grep -q "^# group: Flags" /usr/share/unicode/emoji/emoji-test.txt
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
# Whoever sees the home screen for the first time can try out the swipes. Here it is left with "Skip".
echo "CHECK shot own-lesson"; sleep 8
echo "CHECK tap 50 91.5"
learned() { grep -qx learned=true /home/crumpet/.config/crumpet-phone/lesson; }
# A machine that is too slow may take it for a held one. With KVM the first touch has to do.
[ "$slower" = 1 ] || wait_for 30 learned >/dev/null 2>&1 || { echo "Not skipped yet. Once more."; echo "CHECK tap 50 91.5"; }
check "the lesson about the swipes can be skipped" wait_for 30 learned
sleep $((3 * slower))
echo "CHECK shot own-home"; sleep 8
# Both are dark and have the same picture behind them, so little of it changes: a bit more than a quarter.
echo "CHECK differ own-lesson own-home 0.1"
# Opened as a person does it, by touching the last one of the lowest row near its upper edge. That row
# was too low once, and cut off, so that nothing was there. And the page that is shown while an app opens once stayed over it.
echo "CHECK tap 84 89"
# Only emulated, it can be too slow to see the finger go in time, and shows the menu of a held icon (26 December 2026).
# A touch beside the menu closes it. With KVM the first touch has to do.
[ "$slower" = 1 ] || wait_for 30 has_window market >/dev/null 2>&1 || {
  echo "The touch opened nothing yet. Once more, in case it was taken for a held one."
  echo "CHECK tap 50 40"; sleep $((3 * slower)); echo "CHECK tap 84 89"
}
check "an app opens when it is touched" wait_for 90 has_window market
sleep $((12 * slower))
echo "CHECK shot own-touched"; sleep 8
pkill -u crumpet -x crumpet-market
no_market() { ! pgrep -u crumpet -x crumpet-market; }
check "it can be closed" wait_for 20 no_market
in_shapes own-home
as_user --unit=try-own crumpet-market
check "Crumpet Market opens a window from it" wait_for 90 has_window market
sleep $((12 * slower))
echo "CHECK shot own-market"; sleep 8
echo "CHECK alike own-touched own-market"
# KDE's telephone in our interface, with what calls.sh has for it. First over an open app, where KDE
# only says it and our card shows it. Then locked with the screen dark: nothing of Plasma is here to
# light it. Not calls.sh's number, as the modem's list would hold it already.
another=+16135550147
echo "CHECK modem ring $another"
check "the phone rings in it" wait_for 30 calls "(ringing-in)"
sleep $((4 * slower))
echo "CHECK shot own-ringing"; sleep 8
echo "CHECK modem hangup"
check "it stops when they give up" wait_for 30 no_calls
echo "CHECK hands off"; sleep 3
loginctl lock-sessions
check "it is locked again" wait_for 30 locked true
# For a minute and a half after the last call it stays awake.
check "it goes dark again" wait_for 130 dark ": off"
echo "CHECK modem ring $another"
check "the phone rings while it is dark" wait_for 30 calls "(ringing-in)"
check "the call lights the screen" wait_for 20 dark ": on"
check "the telephone opens by itself" wait_for 30 has_window dialer
sleep $((2 * slower))
echo "CHECK shot own-ringing-locked"; sleep 8
echo "CHECK differ own-lock own-ringing-locked"
check "the call can be taken" app CallUtils accept ss "$(modem)" "$(this_call "(ringing-in)")"
echo "CHECK modem-did answers $another"
check "one can talk" wait_for 30 calls "(active)"
check "it is still locked" locked true
echo "CHECK modem hangup"
check "the call ends when they hang up" wait_for 30 no_calls
loginctl unlock-sessions
check "it can be unlocked after a call" wait_for 30 locked false
# The PIN of the lock screen, typed as a person would, through KDE's locker, PAM and the system part.
wrong_ones() { is "$(cut -d' ' -f1 /var/lib/crumpet-os/lock-screen/wrong)" "$1"; }
check "a PIN for the lock screen can be chosen" pin '2580\n' lock-screen choose ask
loginctl lock-sessions
check "it locks with a PIN" wait_for 30 locked true
wake; sleep $((2 * slower))
echo "CHECK key 1 1 1 1 ret"
check "a wrong PIN is counted" wait_for 30 wrong_ones 1
check "and does not open it" locked true
wake; echo "CHECK shot own-wrong-pin"; sleep 8
check "nor a moment later" locked true # It is counted before it is compared.
# Whoever finds the phone can call for help without the PIN. What the page then does is in emergency.sh.
echo "CHECK key up"; sleep $((2 * slower))
echo "CHECK tap 50 94.5"
check "the lock screen's button opens emergency calls" wait_for 60 page_there
wake; sleep $((3 * slower))
echo "CHECK shot own-emergency"; sleep 8
echo "CHECK differ own-wrong-pin own-emergency"
check "it does not open the phone" locked true
systemctl --machine=crumpet@.host --user stop crumpet-emergency
echo "CHECK key 2 5 8 0 ret"
check "the PIN opens it" wait_for 30 locked false
loginctl unlock-sessions # Or what follows would not be seen.
check "the PIN can be taken away" pin '2580\n' lock-screen choose open
# The other PIN, before the system is changed. Whoever asks waits for as long as the question is
# there, but only the picture shows what it says. Nobody answers, so it stays until the end.
check "a PIN for changes can be chosen" pin '2580\n' choose ask
echo "CHECK shot own-before-question"; sleep 8
as_user --unit=try-change crumpet-os-update remove htop
sleep $((6 * slower))
echo "CHECK shot own-question"; sleep 8
echo "CHECK differ own-before-question own-question"
check "the question is there" systemctl --machine=crumpet@.host --user is-active try-change
systemctl --machine=crumpet@.host --user stop try-change
check "it can be switched off again" pin '2580\n' choose open
echo "CHECK hands on"
check "Crumpet's own phone interface is still running" own_phone
as_user --wait crumpet-phone-switch plasma
check "Plasma Mobile comes back" wait_for 90 shell_up
sleep $((20 * slower))
echo "CHECK shot home-again"; sleep 8
