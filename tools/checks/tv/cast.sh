# Phones and computers cast to the TV. What they may do is tested while it is built. Here it is
# whether the question comes up, and whether a film then plays, locked in, with this KWin.
# In English, since its window is found by its name, and the device speaks French by now.
# With --only it also listens to a sender on the device itself.
here=$(ip -4 -o addr show scope global | awk '{ sub("/.*", "", $4); print $4; exit }')
as_user --unit=try-cast --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-cast --only "$here"
check "Cast to this TV opens a window" wait_for 60 has_window "cast to this tv"
sleep $((5 * slower))
echo "CHECK shot cast"; sleep 8
# The TV fetches nothing from its own address, so the film is sent
# along, short enough for one message. It writes down each thing that it hears.
rm -rf /tmp/cast; mkdir /tmp/cast
ffmpeg -v error -f lavfi -i testsrc=size=160x90:rate=1/4:duration=80 -c:v libx264 -tune zerolatency -g 2 -crf 51 -pix_fmt yuv420p \
  -f hls -hls_time 8 -hls_list_size 0 /tmp/cast/film.m3u8
cat > /tmp/cast/sender.py <<'END'
import base64, json, socket, struct, sys, time
line = socket.create_connection((sys.argv[1], 46899), 10)
def say(what, more):
    text = json.dumps(more).encode()
    line.sendall(struct.pack("<IB", len(text) + 1, what) + text)
def part(name):
    return "data:video/mp2t;base64," + base64.b64encode(open("/tmp/cast/" + name, "rb").read()).decode()
film = "".join(part(one.strip()) + "\n" if one.startswith("film") else one for one in open("/tmp/cast/film.m3u8"))
say(11, {"version": 3})
say(14, {"displayName": "The check"})
say(1, {"container": "application/vnd.apple.mpegurl", "content": film})
line.settimeout(None)
heard = line.makefile("rb")
while head := heard.read(5):
    size, what = struct.unpack("<IB", head)
    print(what, heard.read(size - 1).decode(), flush=True)
END
python3 /tmp/cast/sender.py "$here" > /tmp/cast/heard 2>&1 &
sender=$!
cast_log() { cat /tmp/cast/heard; journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-cast.service | cut -c1-300; }
films() { pgrep -u crumpet -x mpv; }
# 6 is how the film is doing: state 1 is playing.
plays() { cast_log; python3 -c 'import json, sys
now = [json.loads(line[2:]) for line in open("/tmp/cast/heard") if line.startswith("6 ")]
sys.exit(not any(one.get("state") == 1 and one.get("time", 0) > 2 for one in now))'; }
# Its own look at the disk: what it has to see is there, and none of the rest.
locked_in() {
  local root bad=0 path
  root=/proc/$(films | head -1)/root
  ls "$root/" && [ -e "$root/usr/bin/mpv" ] || return 1
  for path in home var/home var/lib var/log root run/dbus run/user/1000 etc/passwd; do [ ! -e "$root/$path" ] || { echo "it sees /$path"; bad=1; }; done
  return $bad
}
# The sound service that it has plays, and does nothing else for it (session/sound.conf).
only_sound() {
  local at=/run/user/1000/crumpet-cast-sound/native
  # That it is this one which the player got, and not the session's.
  [ "$(stat -Lc %d:%i "/proc/$(films | head -1)/root/run/user/sound/native")" = "$(stat -Lc %d:%i $at)" ] || return 1
  person pactl -s unix:$at info && ! person pactl -s unix:$at load-module module-null-sink sink_name=checked
}
asks() { cast_log; grep "Asking about" <(cast_log); }
no_film() { ! films; }
unasked() { cast_log; kill -0 $sender && ! films; }
check "the TV asks" wait_for 60 asks
check "nothing plays before someone at the TV said yes" unasked
echo "CHECK shot cast-question"; sleep 8
# For its first second the question takes no OK, and the picture has taken longer.
echo "CHECK key ret"
# The first yes on a TV leads to another question: whether phones may always find it.
sleep $((5 * slower))
check "and not before the second question has an answer" unasked
echo "CHECK shot cast-always"; sleep 8
echo "CHECK key ret"
check "then the film plays" wait_for 60 plays
check "what plays it sees nothing of the person's files" locked_in
check "it can play sound, and load nothing into the sound service" only_sound
echo "CHECK shot cast-film"; sleep 8
# OK pauses it, and goes on with it. The sender hears of both. What it is now is in the last such line.
now() { cast_log; grep '^6 ' /tmp/cast/heard | tail -1 | grep "\"state\":$1[,}]"; }
echo "CHECK key ret"
check "OK pauses the film" wait_for 10 now 2
echo "CHECK key ret"
check "and lets it go on" wait_for 10 now 1
# Back closes the film and not the page. What is locked in has to go with it.
still_there() { person systemctl --user is-active try-cast.service; }
# It has to be in the middle of it, or it would end without Back too.
in_the_middle() { cast_log; films && grep '^6 ' /tmp/cast/heard | tail -1 | python3 -c 'import json, sys
now = json.loads(input()[2:]); sys.exit(not (now["state"] == 1 and now["time"] < 60))'; }
check "the film goes on until then" in_the_middle
echo "CHECK key esc"
check "Back ends the film" wait_for 10 no_film
free_again() { cast_log; grep '^6 ' /tmp/cast/heard | tail -1 | grep '"state":0'; }
check "the sender is told" wait_for 10 free_again
check "and only the film" still_there
kill $sender
systemctl --machine=crumpet@.host --user stop try-cast
# That yes turned it on.
rm -rf /tmp/cast /var/home/crumpet/.config/crumpet-cast/{always,chosen}
# All that player.cpp names, and what whepclientsrc itself looks for.
screen_parts() {
  local part bad=0
  for part in whepclientsrc webrtcbin nicesrc nicesink dtlsdec srtpdec rtpvp8depay rtpopusdepay opusdec opusenc \
    audiotestsrc audiomixer audioconvert audioresample matroskamux queue fdsink; do
    gst-inspect-1.0 $part > /dev/null || { echo "$part is missing"; bad=1; }
  done
  return $bad
}
check "what shows a computer's screen is complete" screen_parts
