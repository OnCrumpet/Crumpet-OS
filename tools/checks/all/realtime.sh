# A program that plays sound takes over how long it may run before all others. Told "0", Linux ends it
# now and then while the device is busy: Crumpet Market vanished in the middle of installing. No answer and
# no number are no good answers either.
sound_time() {
  local told; told=$(bus get-property org.freedesktop.portal.Desktop /org/freedesktop/portal/desktop org.freedesktop.portal.Realtime RTTimeUSecMax)
  echo "told: $told"; [[ $told =~ ^x\ [1-9][0-9]*$ ]]
}
check "programs with sound are given time to play it" wait_for 60 sound_time
# What such a program then lives with, and whatever it starts. It asks a moment after it starts, and
# until then there is no limit, so "unlimited" says that nobody asked. Here only the sound server's own
# pretend loudspeaker lets it play.
sound_limit() {
  wait_for 60 person pactl info || return 1
  person bash -c '
    pw-cat --playback --raw /dev/zero & player=$!
    for ((try = 0; try < 60 * $1; try++)); do
      limit=$(grep "^Max realtime timeout" /proc/$player/limits) || break
      [[ $limit == *unlimited* ]] || break; sleep 1
    done
    kill $player; echo "$limit"; [[ $limit =~ timeout\ +[1-9][0-9]*\ +[1-9][0-9]*\  ]]' limit "$slower"
}
check "Linux does not end a program for playing sound" sound_limit
# With another number the users after it would move too, and lose their files at an update.
check "the user that gives out this time keeps its number" is "$(id -u rtkit)" 133
