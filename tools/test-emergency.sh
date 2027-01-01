#!/bin/bash
# Tries emergency calls with the real ModemManager and a pretend modem, without a phone or an image.
#
# test-emergency.sh PROGRAM     as root, on Arch with modemmanager, polkit and dbus, and where nothing else needs
#                               them: a container, for example. PROGRAM is phone/emergency's emergency-call.
#
# No call can leave the pretend modem. Still no real emergency number is called: its SIM card names one that is
# invented, 555012. The one exception is 112, which our program falls back to by itself. Before every try it is
# made sure that the modem ModemManager has is the pretend one.
set -u
program=$(realpath "$1") here=$(dirname "$(realpath "$0")")
if [ -z "${APART:-}" ]; then
  APART=1 exec unshare --mount --propagation private bash "$0" "$program"
fi
work=$(mktemp -d)
chmod 755 "$work" # polkit gives up its rights, and has to reach the bus.
mkdir -m 700 "$work/mine"; export XDG_RUNTIME_DIR=$work/mine
export DBUS_SYSTEM_BUS_ADDRESS=unix:path=$work/bus CRUMPET_LANGUAGE=$work/locale.conf
echo LANG=en_CA.UTF-8 > "$CRUMPET_LANGUAGE"
cat > "$work/bus.conf" <<END
<busconfig><type>system</type><servicedir>$work/services</servicedir><listen>unix:path=$work/bus</listen><auth>EXTERNAL</auth>
<policy context="default"><allow user="*"/><allow own="*"/><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/></policy></busconfig>
END
# Two services that do not run and can't start, as before the phone's own files are unlocked. It is written down when
# somebody has the bus start one.
mkdir "$work/services"
for name in org.freedesktop.login1 org.freedesktop.NetworkManager; do
  printf '#!/bin/sh\necho %s >> %s\nexit 1\n' $name "$work/started" > "$work/services/$name.sh"
  chmod 755 "$work/services/$name.sh"
  printf '[D-BUS Service]\nName=%s\nExec=%s\nUser=root\n' $name "$work/services/$name.sh" > "$work/services/$name.service"
done
: > "$work/started"
running=()
started() { running+=($!); }
trap 'kill "${running[@]}" 2>/dev/null; rm -rf "$work"' EXIT
dbus-daemon --config-file="$work/bus.conf" --nofork & started
until [ -S "$work/bus" ]; do sleep 0.1; done
/usr/lib/polkit-1/polkitd --no-debug >/dev/null 2>&1 & started
# What ModemManager reads about a port. It only looks at names.
mkdir -p "$work/rules" "$work/sys/bus/platform" "$work/sys/drivers/pretend" "$work/sys/device/tty"

failures=0
check() { local what=$1; shift; if "$@"; then echo "ok    $what"; else echo "FAIL  $what"; failures=$((failures + 1)); fi; }
soon() { local end=$((SECONDS + $1)); shift; until "$@"; do [ $SECONDS -lt $end ] || return 1; sleep 0.2; done; }
tell() { python3 -c 'import socket,sys; s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); s.sendall((sys.argv[2]+"\n").encode())' "$work/control" "$1"; }
did() { grep -qx "$1" "$work/did"; }
times() { grep -cx "$1" "$work/did"; }
said() { grep -qx "$1" "$work/said"; }
last() { [ "$(tail -n 1 "$work/said")" = "$1" ]; }
state() { [ "$("$program" state)" = "$1" ]; }
mm() { mmcli -m any --output-keyvalue 2>/dev/null; }
is_state() { mm | grep -Eq "^modem\.generic\.state +: $1$"; }
only_pretend() { [ "$(mmcli -L | grep -c /Modem/)" = 1 ] && mm | grep -Eq "^modem\.generic\.model +: Pretend modem$"; }
modem_pids=()
fresh() { # [no-sim]: a modem from the start, and a ModemManager that knows only it
  [ ${#modem_pids[@]} = 0 ] || { kill "${modem_pids[@]}"; wait "${modem_pids[@]}"; } 2>/dev/null
  umount /sys/class/tty /usr/lib/udev/rules.d 2>/dev/null
  rm -f "$work/control" "$work/name"; : > "$work/did"; : > "$work/said"
  MODEM=${1:-} python3 "$here/modem.py" --pty "$work/control" "$work/did" > "$work/name" & modem_pids=($!); started
  soon 5 test -s "$work/name"
  local tty; tty=$(basename "$(dirname "$(cat "$work/name")")")$(basename "$(cat "$work/name")")
  # ModemManager opens /dev/NAME.
  ln -sf "$(cat "$work/name")" "/dev/$tty"
  rm -rf "$work/class"; mkdir -p "$work/class" "$work/sys/device/tty/$tty"
  ln -s "$work/sys/device/tty/$tty" "$work/class/$tty"
  ln -sfn "$work/sys/bus/platform" "$work/sys/device/tty/$tty/subsystem"
  ln -sfn "$work/sys/drivers/pretend" "$work/sys/device/tty/$tty/driver"
  mount --bind "$work/class" /sys/class/tty
  # One thing to set on a line is all that ModemManager reads by itself.
  printf "KERNEL==\"$tty\", ENV{%s}=\"1\"\n" ID_MM_CANDIDATE ID_MM_DEVICE_PROCESS > "$work/77-mm-pretend.rules"
  mount --bind "$work" /usr/lib/udev/rules.d
  echo "action=add,subsystem=tty,name=$tty" > "$work/events"
  ModemManager --test-no-udev --no-auto-scan --initial-kernel-events="$work/events" --log-level=DEBUG > "$work/mm.log" 2>&1 & modem_pids+=($!); started
  soon 60 only_pretend || { tail -50 "$work/mm.log"; echo "FAIL  there is no pretend modem"; exit 1; }
}
calls() { only_pretend || { echo "FAIL  another modem"; exit 1; }; : > "$work/said"; "$program" call "$1" > "$work/said" 2> "$work/errors" & call=$!; }
over() { ! kill -0 "$call" 2>/dev/null; }
code() { soon 60 over || { kill "$call"; return 1; }; wait "$call"; [ $? = "$1" ]; }

fresh
mmcli -m any --enable >/dev/null
check "the SIM card's number counts" "$program" may 555012
check "an ordinary one does not" eval '! "$program" may 5550123'
check "911 comes first in Canada" eval '[ "$("$program" numbers | tr "\n" " ")" = "911 112 555012 " ]'
calls 5550123; check "an ordinary number is refused" code 2
soon 20 is_state registered; calls 999; check "999 is not one in Canada" code 2
check "and nothing was dialled" eval '! grep -q "^calls" "$work/did"'

soon 20 is_state registered
calls 555012
check "the modem dials" soon 10 did "calls 555012"
check "it says so" soon 5 said "dialing 555012"
check "they answer" soon 15 said "active 555012"
check "another program sees the call" state "active 555012"
check "a key is heard at the other end" eval '"$program" tone 5 && did "tone 5"'
"$program" call 911 > "$work/second" & second=$!
check "a second wish joins the same call" soon 10 grep -qx "active 555012" "$work/second"
check "and no other number is dialled" [ "$(times 'calls .*')" = 1 ]
"$program" hang-up
check "one can hang up" soon 10 did "ends 555012"
check "it ends well" code 0
check "and says so" last ended
check "without doubt" eval '! said unconfirmed'
wait $second
check "for both" [ "$(tail -n 2 "$work/second" | tr "\n" " ")" = "active 555012 ended " ]
check "there is none left" state none

calls 555012; soon 15 said "active 555012"
tell "keep on"
"$program" hang-up 2>/dev/null; check "it says when the modem does not let go" [ $? = 1 ]
code 0
# ModemManager tries two commands for one wish.
check "and only one program asked the modem" [ "$(times 'keeps 555012 at .*')" = 2 ]
tell "keep off"; tell hangup

: > "$work/did"; calls 555012
check "the next call is there" soon 15 said "active 555012"
check "it says when it does" "$program" hang-up
check "and the modem has ended it" did "ends 555012"
code 0

calls 555012; soon 15 said "active 555012"
python3 -c 'import socket,sys; socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM).sendto(sys.argv[2].encode(), sys.argv[1]+"/crumpet-emergency-call")' \
  "$XDG_RUNTIME_DIR" "$(busctl tree --list org.freedesktop.ModemManager1 | grep /Call/ | tail -n 1)"
check "if the one that said it ends the call is gone, it ends too" code 0

calls 555012; soon 15 said "active 555012"; : > "$work/did"
kill -STOP "${modem_pids[1]}"
"$program" hang-up 2>/dev/null; check "hanging up says when ModemManager does not answer" [ $? = 2 ]
# A question is given up after five seconds, and the next comes as late. Here the time is what is tried.
sleep 7
check "a call is not over because ModemManager is quiet" eval '! over'
kill -CONT "${modem_pids[1]}"
check "it ends when ModemManager is back" soon 30 did "ends 555012"
check "and the program with it" code 0
check "which has no doubt then" eval 'last ended && ! said unconfirmed'
DBUS_SYSTEM_BUS_ADDRESS=unix:path=$work/none "$program" hang-up 2>/dev/null; check "hanging up says when there is no bus" [ $? = 2 ]

calls 555012; soon 15 said "active 555012"
tell hangup
check "it ends when the other side hangs up" code 0
check "with the word for it" last ended
check "and without doubt" eval '! said unconfirmed'

calls 555012; soon 15 said "active 555012"
kill -9 "$call"; wait "$call" 2>/dev/null
check "the call goes on when the program is killed" state "active 555012"
"$program" hang-up
check "and can be ended by the next" soon 10 state none


# What a call does that is told to end before there is one that hang-up could end.
calls 555012; soon 15 said "active 555012"
tell "keep on"
python3 -c 'import socket,sys; socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM).sendto(b"", sys.argv[1]+"/crumpet-emergency-call")' "$XDG_RUNTIME_DIR"
check "a call that hangs up itself ends" code 0
check "and says when the modem did not confirm it" [ "$(tail -n 2 "$work/said" | tr "\n" " ")" = "unconfirmed ended " ]
tell "keep off"; tell hangup

calls 555012; soon 15 said "active 555012"
kill -9 "${modem_pids[1]}"
check "it ends when ModemManager is gone" code 0
check "and says that the call may go on" [ "$(tail -n 2 "$work/said" | tr "\n" " ")" = "unconfirmed ended " ]
fresh; mmcli -m any --enable >/dev/null; soon 20 is_state registered

tell "refuse 555012"; : > "$work/did"
calls 555012
check "when the modem refuses a number, 112 is called" soon 15 did "calls 112"
check "and the person is told" soon 10 said "active 112"
"$program" hang-up; check "it ends" code 0
fresh; mmcli -m any --enable >/dev/null; soon 20 is_state registered
tell "drop 555012"
calls 555012
check "when the network drops a number before it rings, 112 is called" soon 20 did "calls 112"
"$program" hang-up; check "and that ends too" code 0
tell "refuse 555012"; tell "refuse 112"
calls 555012; check "when nothing works, it says so" code 3
check "with the word for it" last "failed refused"

fresh; mmcli -m any --enable >/dev/null; soon 20 is_state registered
calls 555012; soon 10 said "dialing 555012"
"$program" hang-up
check "hanging up while it dials" soon 10 code 0
check "does not call 112 instead" eval '! did "calls 112"'

# Any app could do this once, also one that is shut in and only has the internet: then nobody could call for help.
calls 555012
setpriv --reuid=12345 --clear-groups python3 - "$XDG_RUNTIME_DIR" <<'PY'
import os, socket, sys, time
s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
for _ in range(50):
    for name in (f"{sys.argv[1]}/crumpet-emergency-call", "\0crumpet-emergency-call-0", "\0" + f"{sys.argv[1]}/crumpet-emergency-call", ("\0" + f"{sys.argv[1]}/crumpet-emergency-call").ljust(108, "\0")):
        try: s.sendto(b"x", name)
        except OSError: pass
    time.sleep(0.01)
PY
check "nobody else can stop a call" soon 15 said "active 555012"
"$program" hang-up; check "its own person can" code 0

: > "$work/did"
tell "ring +16135550123"
soon 15 eval 'mmcli -m any --voice-list-calls | grep -q ringing-in'
calls 555012
check "an ordinary call makes room" soon 20 did "calls 555012"
check "by ending" soon 5 did "ends +16135550123"
"$program" hang-up; code 0

mmcli -m any --disable >/dev/null
check "the modem is off" is_state disabled
calls 1234
check "a number that helps nowhere is refused" code 2
check "and does not switch the modem on" is_state disabled
check "the bus can start what a call does not need" eval 'busctl call org.freedesktop.login1 / org.freedesktop.DBus.Peer Ping 2>/dev/null; grep -q login1 "$work/started"'
: > "$work/started"
calls 555012
check "it is switched on for the call" soon 30 did "calls 555012"
check "and the call works" soon 15 said "active 555012"
check "without waiting for anything to start" [ ! -s "$work/started" ]
"$program" hang-up; code 0
mmcli -m any --disable >/dev/null
dbus-monitor --address "$DBUS_SYSTEM_BUS_ADDRESS" "type='method_call'" > "$work/asked" 2>/dev/null & asked=($!); started
for name in org.freedesktop.login1 org.freedesktop.NetworkManager; do
  # These answer everything with nothing.
  DBUS_SESSION_BUS_ADDRESS=$DBUS_SYSTEM_BUS_ADDRESS dbus-test-tool echo --session --name=$name >/dev/null 2>&1 & asked+=($!); started
  soon 5 eval "busctl --list | grep -q '^$name .*dbus-test-tool'"
done
calls 555012; soon 30 said "active 555012"
check "the phone is asked to stay awake if it can" grep -q "An emergency call" "$work/asked"
check "and to leave the flight mode" grep -q WwanEnabled "$work/asked"
kill "${asked[@]}"
"$program" hang-up; code 0

kill "${modem_pids[@]}"; wait "${modem_pids[@]}" 2>/dev/null; modem_pids=()
soon 20 eval '! mmcli -L | grep -q /Modem/'
rm -f "$XDG_RUNTIME_DIR/crumpet-emergency-call"
"$program" call 112 > "$work/early" 2>/dev/null & call=$!
soon 5 [ -S "$XDG_RUNTIME_DIR/crumpet-emergency-call" ]
"$program" hang-up
check "one can hang up before there is a modem" soon 5 code 0
check "and it does not say that it failed" [ "$(cat "$work/early")" = ended ]
"$program" call 555012 > "$work/early" 2>/dev/null & call=$!
fresh
check "a number that only the SIM card knows waits for a modem that is starting" soon 20 did "calls 555012"
"$program" hang-up; code 0

fresh; mmcli -m any --enable >/dev/null; soon 20 is_state registered
tell "network off"; soon 30 eval '! is_state registered'
calls 999
check "without a network nobody knows whether 999 helps here, so 112 is called" soon 30 did "calls 112"
"$program" hang-up; code 0
calls 555012
check "without a network the SIM card's number goes out" soon 20 did "calls 555012"
"$program" hang-up; code 0

fresh no-sim
check "without a SIM card, ModemManager gives up on the modem" is_state failed
check "999 counts then" "$program" may 999
calls 112
check "a call works all the same" soon 20 said "active 112"
"$program" hang-up; check "and ends" code 0

kill "${modem_pids[@]}"; wait "${modem_pids[@]}" 2>/dev/null
# A machine with a real modem never gets this far: only_pretend above allows one modem, and that one is gone now.
soon 20 eval '! mmcli -L | grep -q /Modem/' || { echo "FAIL  there is still a modem"; exit 1; }
began=$SECONDS; "$program" call 112 > "$work/said" 2> "$work/errors" & call=$!; check "without a modem it gives up" code 3
check "says so" last "failed no-modem"
check "and waited for one to appear" [ $((SECONDS - began)) -ge 15 ]
[ $failures = 0 ] && echo "All is well" || { echo "$failures went wrong"; exit 1; }
