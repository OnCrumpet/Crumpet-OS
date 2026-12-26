# A program that plays sound takes over how long it may run before all others. Told "0", Linux ends it
# now and then while the device is busy: Crumpet Market vanished in the middle of installing. No answer and
# no number are no good answers either.
sound_time() {
  local told; told=$(bus get-property org.freedesktop.portal.Desktop /org/freedesktop/portal/desktop org.freedesktop.portal.Realtime RTTimeUSecMax)
  echo "told: $told"; [[ $told =~ ^x\ [1-9][0-9]*$ ]]
}
check "programs with sound are given time to play it" wait_for 60 sound_time
# What such a program then lives with, and whatever it starts. It asks a moment after it starts, and
# until then there is no limit, so "unlimited" says that nobody asked.
sound_limit() {
  person bash -c '
    pw-cat --playback --raw /dev/zero & player=$!
    for try in {1..60}; do
      limit=$(grep "^Max realtime timeout" /proc/$player/limits) || break
      [[ $limit == *unlimited* ]] || break; sleep 1
    done
    kill $player; echo "$limit"; [[ $limit =~ timeout\ +[1-9][0-9]*\ +[1-9][0-9]*\  ]]'
}
check "Linux does not end a program for playing sound" sound_limit
