# Without this the first program that plays through ALSA keeps the sound card, and videos stand still.
check "programs share the sound card" test -e /etc/alsa/conf.d/99-pipewire-default.conf
# A restart often goes well even with it, so whether there is sound now would not show it. PipeWire has to be
# in the list: a list that nobody could read is no answer.
sound_starts() { find /etc/systemd/user /usr/lib/systemd/user -path '*.wants/*' -printf '%f\n'; }
sound_plays() { pgrep -x fluidsynth; [ $? != 1 ]; }
sound_alone() { sound_starts | grep -x pipewire.service && ! sound_starts | grep -x fluidsynth.service && ! sound_plays; }
check "no player of notes takes the sound card first" sound_alone
