# Calls, texts and contacts, with ModemManager and a pretend modem. The number is one of those
# that are never given to anybody.
someone=+16135550123
app() { local name=$1; shift; bus call "org.kde.telephony.$name" "/org/kde/telephony/$name/tel/mm" "org.kde.telephony.$name" "$@"; }
texts() { bus call org.kde.spacebar.Daemon /Daemon org.kde.spacebar.Daemon "$@"; }
on_network() { person mmcli -m any --output-keyvalue | tee /dev/stderr | grep -Eq "^modem.generic.state +: (registered|connected)"; }
calls() { person mmcli -m any --voice-list-calls | tee /dev/stderr | grep -q "$1"; }
no_calls() { ! calls "(active)\|(ringing-in)\|(dialing)"; }
this_call() { person mmcli -m any --voice-list-calls | grep "$1" | grep -o "/org/[^ ]*" | tail -1; }
modem() { person mmcli -L | grep -o "/org/[^ ]*"; }
got_text() { texts messagesForNumber assi 1 "$someone" "" 0 | tee /dev/stderr | grep -q "$1"; }
knows_name() { app ContactUtils displayString s "$someone" | tee /dev/stderr | grep -q "Mina Okafor"; }
show() { # NAME WINDOW PROGRAM... opens an app, for a picture
  local name=$1 window=$2; shift 2
  as_user --unit="try-$name" "$@"
  check "the app for $name opens a window" wait_for 90 has_window "$window"
  sleep $((8 * slower))
  echo "CHECK shot $name"; sleep 8
}
close() { systemctl --machine=crumpet@.host --user stop "try-$1"; }
# The log at the end holds only its last lines, so here is where it crashed.
never_crashed() { ! coredumpctl info --no-pager "$1" 2>/dev/null | sed -n '1,60{s/^ *//;p}' | tee /dev/stderr | grep -q .; }
# Someone the phone knows, kept the way Phonebook keeps them.
person bash -c 'mkdir -p ~/.local/share/kpeoplevcard && printf "%s\r\n" BEGIN:VCARD VERSION:3.0 "N:Okafor;Mina;;;" \
  "FN:Mina Okafor" "TEL;TYPE=CELL:+16135550123" END:VCARD > ~/.local/share/kpeoplevcard/mina.vcf'
check "the modem is found and on its network, with nobody's help" wait_for 60 on_network
check "a number has its name" wait_for 30 knows_name
show contacts phonebook plasma-phonebook; close contacts

echo "CHECK modem text $someone Are you there?"
check "a text arrives" wait_for 30 got_text "Are you there?"
check "a text can be sent" texts sendMessage sssasx "$someone" check1 "Yes, à 6 h" 0 0
echo "CHECK modem-did sent $someone Yes, à 6 h"
show texts spacebar spacebar; close texts

show calls dialer plasma-dialer
check "someone can be called" app CallUtils dial ss "$(modem)" "$someone"
echo "CHECK modem-did answered by $someone"
check "they answer" wait_for 30 calls "(active)"
sleep $((4 * slower))
echo "CHECK shot in-a-call"; sleep 8
check "one can hang up" app CallUtils hangUp ss "$(modem)" "$(this_call "(active)")"
echo "CHECK modem-did ends $someone"
close calls

echo "CHECK modem ring $someone"
check "the phone rings" wait_for 30 calls "(ringing-in)"
sleep $((4 * slower))
echo "CHECK shot ringing"; sleep 8
echo "CHECK modem hangup"
check "it stops when they give up" wait_for 30 no_calls

is_locked() { bus call org.freedesktop.ScreenSaver /ScreenSaver org.freedesktop.ScreenSaver GetActive | tee /dev/stderr | grep -q "$1"; }
# Without a password any key opens a locked phone, also the one that check.py presses each minute.
echo "CHECK hands off"; sleep 3
loginctl lock-sessions
check "the phone locks" wait_for 30 is_locked true
# A locked phone turns its screen off after a minute without a touch, which on a slow machine is
# not long. This counts as a touch, and is what KDE does for a call.
touched() { bus call org.kde.Solid.PowerManagement /org/kde/Solid/PowerManagement org.kde.Solid.PowerManagement wakeup; }
touched
sleep $((4 * slower))
touched # Half way, as the wallpaper takes its time.
sleep $((4 * slower))
echo "CHECK shot locked"; sleep 8
screen_is() { as_user --pipe --wait --setenv=LC_ALL=C kscreen-doctor --dpms show 2>&1 | tee /dev/stderr | grep -q ": $1"; }
check "the screen can be turned off" person kscreen-doctor --dpms off
check "it is off" wait_for 10 screen_is off
echo "CHECK modem ring $someone"
check "the phone rings while it is locked" wait_for 30 calls "(ringing-in)"
check "the call turns the screen on" wait_for 20 screen_is on
check "the call is on the screen" wait_for 30 has_window dialer
# On a slow machine the call page can take longer than the screen stays on, and turning it on takes a while too.
screen_is on > /dev/null 2>&1 || echo "The screen went off again before the call was on it."
touched
check "the screen is on while it rings" wait_for 20 screen_is on
sleep $((2 * slower))
echo "CHECK shot ringing-locked"; sleep 8
echo "CHECK differ locked ringing-locked"
check "the call can be taken" app CallUtils accept ss "$(modem)" "$(this_call "(ringing-in)")"
echo "CHECK modem-did answers $someone"
touched
check "the screen is on in the call" wait_for 10 screen_is on
sleep $((2 * slower))
echo "CHECK shot in-a-call-locked"; sleep 8
check "it was locked all the time" is_locked true
echo "CHECK differ locked in-a-call-locked"
echo "CHECK modem hangup"
check "the call ends when they hang up" wait_for 30 no_calls
loginctl unlock-sessions
echo "CHECK hands on"
systemctl --machine=crumpet@.host --user stop "app-org.kde.plasma.dialer*" 2>/dev/null
check "the shell is still running after the calls" shell_up
for program in $(grep -v "\.so$" /usr/lib/crumpet-os/made-here); do
  check "${program##*/} never crashed" never_crashed "$program"
done
