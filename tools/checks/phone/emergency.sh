# Emergency calls from a locked phone. Only 555012 is ever dialled here: the pretend SIM card says that it is one for
# emergencies, and nobody has it. Uses what calls.sh has.
pretended=555012
offered() { [ "$(person /usr/lib/crumpet-os/emergency-call numbers | tee /dev/stderr | tr '\r\n' '  ' | xargs)" = "911 112 $pretended" ]; }
# The phone may speak French by now.
page_there() { has_window "Emergency call" || has_window "urgence"; }
on_the_line() { person /usr/lib/crumpet-os/emergency-call state | tee /dev/stderr | grep -q "$1"; }
check "it knows the numbers of the network's country and the SIM card's" offered
check "KDE's lock screen has the button too" grep -q "contents/lockscreen/Emergency.qml" /usr/share/plasma/shells/org.kde.plasma.mobileshell/contents/lockscreen/LockScreen.qml
echo "CHECK hands off"; sleep 3
loginctl lock-sessions
check "the phone locks again" wait_for 30 is_locked true
touched; sleep $((4 * slower))
touched
echo "CHECK shot emergency-before"; sleep 8
# As the button does it. own-interface.sh touches the button itself.
check "the page can be opened" bus call org.freedesktop.systemd1 /org/freedesktop/systemd1 org.freedesktop.systemd1.Manager StartUnit ss crumpet-emergency.service replace
check "it has a window" wait_for 60 page_there
touched; sleep $((4 * slower))
echo "CHECK shot emergency"; sleep 8
echo "CHECK differ emergency-before emergency"
# The third number that is offered, and then "Call".
echo "CHECK tap 71.5 18.7"; sleep $((3 * slower))
touched
echo "CHECK shot emergency-chosen"; sleep 8
echo "CHECK differ emergency emergency-chosen"
echo "CHECK tap 50 90.5"
echo "CHECK modem-did calls $pretended"
check "they answer" wait_for 30 on_the_line "active $pretended"
touched; sleep $((3 * slower))
echo "CHECK shot emergency-call"; sleep 8
echo "CHECK differ emergency-chosen emergency-call"
check "the phone stays locked" is_locked true
echo "CHECK tap 82 89.5"
echo "CHECK modem-did ends $pretended"
check "a touch ends the call" wait_for 30 on_the_line none
systemctl --machine=crumpet@.host --user stop crumpet-emergency
check "it is still locked after that" is_locked true
loginctl unlock-sessions
echo "CHECK hands on"
check "the page never crashed" never_crashed /usr/bin/crumpet-emergency
