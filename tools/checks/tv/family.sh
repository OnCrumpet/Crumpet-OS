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
others_out() { ! runuser -u nobody -- crumpet-os-family status; }
check "nobody but who is signed in gets there" others_out

as_user --wait crumpet-home-switch crumpet
check "the home screen for children starts" wait_for 90 own_home
check "a PIN is chosen for them" pin '2580\n' choose ask
photos=io.github.oncrumpet.photos
check "a child is added" granted "$(child "\"$photos\"")"
lily=$(crumpet-os-family status | python3 -c 'import json, sys; print(json.load(sys.stdin)["children"][0]["id"])')
needed() { pin '2580\n' choose open 2>&1 | tee /dev/stderr | grep -q "children"; }
check "the PIN cannot be switched off under them" needed

# Photos closes when its window does. That it stays when it may is what makes the rest mean something.
open_photos() { as_user --unit=try-held --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-photos; }
photos_run() { systemctl --machine=crumpet@.host --user is-active try-held; }
photos_gone() { ! photos_run; }
check "the child gets the device" granted "{\"do\": \"be\", \"who\": \"$lily\"}"
open_photos
check "an app that the child may open opens" wait_for 60 has_window photos
sleep $((5 * slower))
check "and stays open" photos_run
echo "CHECK shot child"; sleep 8
systemctl --machine=crumpet@.host --user stop try-held
check "the child cannot give the device back" says "This needs the PIN" '{"do": "be", "who": "grown"}'
check "nor with a wrong PIN" says "That is not the PIN" '{"do": "unlock", "pin": "1111"}'
check "a grown-up's PIN is taken" granted '{"do": "unlock", "pin": "2580"}'
check "the app is taken off the child's list" granted "$(child "" "\"id\": \"$lily\", ")"
check "the PIN is over" granted '{"do": "lock"}'
open_photos
check "an app that the child may not open is closed" wait_for 60 photos_gone

# What a keyboard could open beside the apps. They come to an end by themselves, or this waits in vain.
check "the child puts the remote down" granted '{"do": "be", "who": null}'
runner_ends() { timeout $((60 * slower)) systemd-run --machine=crumpet@.host --user --quiet --collect --wait krunner; }
check "nothing else opens while nobody has said who is there" runner_ends
# Without a graphics card KWin has no effects at all, so what it was told counts too.
no_overview() {
  is "$(person kreadconfig6 --file kwinrc --group Plugins --key overviewEnabled)" false &&
    [ "$(bus call org.kde.KWin /Effects org.kde.kwin.Effects isEffectLoaded s overview)" != "b true" ]
}
check "nor by a key of the window system" no_overview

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
check "Plasma Bigscreen is back after that" wait_for 90 shell_up
