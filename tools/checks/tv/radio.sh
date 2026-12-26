# Radio and music. There is no radio without the internet here, so it plays a song from this device. What it does
# with stations is tested while it is built.
radio_says() { bus --json=short get-property org.mpris.MediaPlayer2.crumpetradio /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player PlaybackStatus Metadata | tee /dev/stderr | tr -d '\n' | grep -q "$1.*Check Song"; }
radio_player() { pgrep -u crumpet -x mpv -a | grep "Radio and music" | head -1 | cut -d' ' -f1; }
# What plays sees the folder with the music, nothing else of the person, and no network.
radio_wall() {
  local pid; pid=$(radio_player) && [ -n "$pid" ] || { echo "there is no mpv"; return 1; }
  local home=/proc/$pid/root$radio_home
  ls -la "$home" && [ -e "/proc/$pid/root$radio_music/Check Album/1 Check Song.flac" ] && [ ! -e "$home/.config" ] && [ ! -e "$home/.local" ] || return 1
  local here there; here=$(readlink /proc/1/ns/net) there=$(readlink "/proc/$pid/ns/net")
  [ -n "$here" ] && [ -n "$there" ] && [ "$here" != "$there" ]
}
# It says "Playing" also when nobody can hear it. So this asks the sound service that it has for itself.
radio_sound() {
  local at=/run/user/1000/crumpet-radio-sound/native pid; pid=$(radio_player) && [ -n "$pid" ] || return 1
  [ "$(stat -Lc %d:%i "/proc/$pid/root/run/sound/native")" = "$(stat -Lc %d:%i $at)" ] || return 1
  person pactl -s unix:$at list sink-inputs | tee /dev/stderr | grep -q 'application.name = "Radio and music"' || return 1
  ! person pactl -s unix:$at load-module module-null-sink sink_name=checked
}
radio_home=$(getent passwd crumpet | cut -d: -f6)
# Its name depends on the language of the TV.
radio_music=$(person xdg-user-dir MUSIC)
person mkdir -p "$radio_music/Check Album" $radio_home/.local/share/crumpet-radio
person ffmpeg -v error -f lavfi -i sine=440:duration=600 "$radio_music/Check Album/1 Check Song.flac"
# As if the album had been played before, so that it is on the first page.
person sh -c "cat > ~/.local/share/crumpet-radio/kept.json" <<< '{"form":1,"stations":[],"lately":[{"kind":"album","album":"device\nf\n'"$radio_music"'/Check Album","name":"Check Album"}]}'
as_user --unit=try-radio --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-radio
check "Radio and music opens a window" wait_for 60 has_window radio
echo "CHECK shot radio"; sleep 8
# A key that comes too early does nothing. Once it plays, OK would pause it.
for radio_try in $(seq 15); do
  radio_says Playing > /dev/null 2>&1 && break
  echo "CHECK key down ret"; sleep 4
done
check "OK plays an album from this device" radio_says Playing
check "what plays it sees nothing but the music" wait_for 20 radio_wall
check "it reaches the sound service, and can load nothing into it" wait_for 20 radio_sound
systemctl --machine=crumpet@.host --user stop try-radio
rm -rf "$radio_music/Check Album" $radio_home/.local/share/crumpet-radio $radio_home/.cache/crumpet-radio
