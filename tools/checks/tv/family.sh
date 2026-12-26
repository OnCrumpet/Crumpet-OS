# Children's profiles, with the real PIN and Crumpet's own home screen.
ask() { person python3 -c 'import socket, sys; s = socket.socket(socket.AF_UNIX); s.connect("/run/crumpet-os-family"); s.sendall(sys.argv[1].encode() + b"\n"); print(s.makefile().readline())' "$1" | tee /dev/stderr; }
granted() { local said; said=$(ask "$1") && [ -n "$said" ] && ! grep -q '"error"' <<< "$said"; }
who_is() { ask '{"do": "status"}' | grep -q "\"who\": $1,"; }
says() { ask "$2" | grep -q "\"error\": \"$1"; }
child() { echo "{\"do\": \"save\", \"child\": {${2:-}\"name\": \"Lily\", \"picture\": \"rabbit\", \"apps\": [$1], \"limits\": {\"school\": {}, \"free\": {}}}}"; }

check "the children's profiles answer" who_is '"grown"'
check "and start with the device" systemctl is-enabled crumpet-os-family.socket
# How the home screen knows that no answer is a fault, and not a system without children's profiles.
check "which the home screen can see" test -L /etc/systemd/system/sockets.target.wants/crumpet-os-family.socket
check "they take no child that could not be kept in" says "Children need a device with a PIN" "$(child "")"
# 3 is no answer, which is not the same as a program that did not run.
others_out() { runuser -u nobody -- crumpet-os-family status; is $? 3; }
check "nobody but who is signed in gets there" others_out

check "a PIN is chosen for them" pin '2580\n' choose ask
photos=io.github.oncrumpet.photos
check "a child is added" granted "$(child "\"$photos\"")"
lily=$(crumpet-os-family status | python3 -c 'import json, sys; print(json.load(sys.stdin)["children"][0]["id"])')
needed() { pin '2580\n' choose open 2>&1 | tee /dev/stderr | grep -q "children"; }
check "the PIN cannot be switched off under them" needed
other_home() { local new; new=$(pgrep -u crumpet -x crumpet-home) && [ "$new" != "$old" ]; }
# After the child was added, as the home screen only goes on asking who is there if there is one.
old=$(pgrep -u crumpet -x crumpet-home)
as_user --wait crumpet-home-switch crumpet
check "the home screen for children starts" wait_for 90 other_home

# Photos ends when its window closes. That it stays when it may is what makes the rest mean something.
open_photos() { as_user "$@" --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-photos; }
photos_run() { systemctl --machine=crumpet@.host --user is-active "$1"; }
photos_gone() { [ "$(photos_run "$1")" = inactive ]; }
photos_stay() { local _; for _ in {1..8}; do sleep $((2 * slower)); photos_run "$1" || return 1; done; }
photos_end() { timeout $((90 * slower)) systemd-run --machine=crumpet@.host --user --quiet --collect --wait crumpet-photos; }
# The home screen asks every ten seconds who is there, and as it starts. A new one knows for sure.
renew() { old=$(pgrep -u crumpet -x crumpet-home) && kill "$old" && wait_for 60 other_home; }
open_photos --unit=try-theirs
check "a grown-up opens an app" wait_for 60 has_window photos
check "it stays open" photos_stay try-theirs
check "the child gets the device" granted "{\"do\": \"be\", \"who\": \"$lily\"}"
check "what the grown-up had open is closed" wait_for 60 photos_gone try-theirs
open_photos --unit=try-held
check "an app that the child may open opens" wait_for 60 has_window photos
check "and stays open" photos_stay try-held
echo "CHECK shot child"; sleep 8
# The service asks the kernel for the card behind an address, from inside its own fence. Without that, a tablet
# that is always allowed would silently need the PIN each time.
# The network card has a number from the start: udev gives one to a card that only has a made-up one, a moment after
# it appeared, and the kernel then forgets every neighbour of that card.
neighbour() {
  ip link add try-own address 02:00:00:00:00:01 type dummy && udevadm settle --timeout=30 || return 1
  ip addr add 192.0.2.1/24 dev try-own && ip link set try-own up && ip neigh replace 192.0.2.7 lladdr 02:00:00:00:00:0a dev try-own nud permanent
}
known() { ip neigh show to 192.0.2.7 | grep -q "lladdr 02:00:00:00:00:0a"; }
check "there is a tablet on a network" neighbour
lent() { ask '{"do": "status"}' | python3 -c 'import json, sys; print(json.load(sys.stdin)["lent"] or "")'; }
kept_own() { ask '{"do": "status"}' | python3 -c 'import json, sys; now = json.load(sys.stdin); sys.exit(now["kept"] is not True or not now["children"][0]["own"])'; }
check "the PIN allows it for good" granted '{"do": "unlock", "pin": "2580"}'
check "for this child" granted "{\"do\": \"lend\", \"who\": \"$lily\", \"on\": true, \"always\": true}"
check "whose card the kernel still knows" known
check "it shows something" granted "{\"do\": \"take\", \"lent\": \"$(lent)\", \"phone\": \"192.0.2.7\"}"
check "and is known from then on" kept_own
check "the PIN is over again" granted '{"do": "lock"}'
check "the child goes on with it without the PIN" granted "{\"do\": \"lend\", \"who\": \"$lily\", \"on\": true}"
check "and the TV knows it" granted "{\"do\": \"take\", \"lent\": \"$(lent)\", \"phone\": \"192.0.2.7\"}"
check "but not with another" says "Only their own" "{\"do\": \"take\", \"lent\": \"$(lent)\", \"phone\": \"192.0.2.8\"}"
check "that is over" granted "{\"do\": \"lend\", \"who\": \"$lily\", \"on\": false}"
ip link delete try-own
# A wish for an app is no way to get it.
weather=io.github.oncrumpet.weather
wished() { ask '{"do": "status"}' | python3 -c 'import json, sys; c = json.load(sys.stdin)["children"][0]; sys.exit(c["wishes"] != [sys.argv[1]] or c["apps"] != [sys.argv[2]])' "$1" "$2"; }
check "the child wishes for an app" granted "{\"do\": \"wish\", \"who\": \"$lily\", \"app\": \"$weather\", \"on\": true}"
check "which is kept, and is not among their apps" wished $weather $photos
aside() { ask '{"do": "status"}' | python3 -c 'import json, sys; c = json.load(sys.stdin)["children"][0]; sys.exit(c["aside"] != sys.argv[2:] or c["apps"] != [sys.argv[1]])' "$@"; }
check "the child puts an app away" granted "{\"do\": \"aside\", \"who\": \"$lily\", \"app\": \"$photos\", \"on\": true}"
check "which is still theirs" aside $photos $photos
check "and gets it back without the PIN" granted "{\"do\": \"aside\", \"who\": \"$lily\", \"app\": \"$photos\", \"on\": false}"
check "so that it is there again" aside $photos
check "the child chooses another picture" granted "{\"do\": \"look\", \"who\": \"$lily\", \"picture\": \"fox\"}"
is_fox() { ask '{"do": "status"}' | grep -q '"picture": "fox"'; }
check "and has it from then on" is_fox
check "the child cannot give the device back" says "This needs the PIN" '{"do": "be", "who": "grown"}'
check "nor with a wrong PIN" says "That is not the PIN" '{"do": "unlock", "pin": "1111"}'
check "a grown-up's PIN is taken" granted '{"do": "unlock", "pin": "2580"}'
check "the app is taken off the child's list" granted "$(child "" "\"id\": \"$lily\", ")"
check "the PIN is over" granted '{"do": "lock"}'
check "the app is closed" wait_for 60 photos_gone try-held
check "and closed again when it is opened" photos_end

# What a keyboard could open beside the apps. It comes to an end by itself, or this waits in vain.
check "the child puts the remote down" granted '{"do": "be", "who": null}'
check "the home screen starts again if it stops" renew
# Once it ended, but not with a 0, and nothing told why (26 December 2026). Now systemd says how, and the program what it said last.
runner_ends() { timeout $((60 * slower)) systemd-run --machine=crumpet@.host --user --collect --wait krunner || { journalctl -b --no-pager -n 40 _COMM=krunner + _COMM=systemd-coredum | cut -c1-300; false; }; }
check "nothing else opens while nobody has said who is there" runner_ends
no_runner_keys() { [ -d /usr/share/kglobalaccel ] && [ ! -e /usr/share/kglobalaccel/org.kde.krunner.desktop ]; }
# What KWin was told counts too: it leaves out some effects without a graphics card.
no_overview() {
  local effect group key
  for effect in overview windowview; do
    is "$(person kreadconfig6 --file kwinrc --group Plugins --key ${effect}Enabled)" false || return 1
    is "$(bus call org.kde.KWin /Effects org.kde.kwin.Effects isEffectLoaded s $effect)" "b false" || return 1
  done
  for group in TabBox TabBoxAlternative; do
    for key in ShowTabBox HighlightWindows; do
      is "$(person kreadconfig6 --file kwinrc --group $group --key $key)" false || return 1
    done
  done
}
check "nor by a key of the window system, which shows no windows either" no_overview
check "no key starts programs past the home screen" no_runner_keys

# Whoever has the device now may be a child, so a sign-in does not lead to Bigscreen.
old=$(pgrep -u crumpet -x crumpet-home)
as_user --wait crumpet-home-switch bigscreen
check "Crumpet's own home screen comes, though Bigscreen was chosen" wait_for 90 other_home

# Each time it is ended, more often than systemd usually puts up with.
comes_back() {
  for _ in {1..7}; do
    wait_for 30 who_is null || return 1
    systemctl kill -s KILL crumpet-os-family.service || return 1
  done
  wait_for 30 who_is null
}
check "the children's profiles come back however often they stop" comes_back

check "the PIN lets a grown-up in" granted '{"do": "unlock", "pin": "2580"}'
check "and back to their own home screen" granted '{"do": "be", "who": "grown"}'
check "the child is removed" granted "{\"do\": \"remove\", \"who\": \"$lily\"}"
check "the PIN can be switched off again" pin '2580\n' choose open
as_user --wait crumpet-home-switch bigscreen
check "Plasma Bigscreen comes again after that" wait_for 90 bigscreen_up
check "and Crumpet's own home screen, as before" to_own
