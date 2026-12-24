# Without this the first program that plays through ALSA keeps the sound card, and videos stand still.
check "programs share the sound card" test -e /etc/alsa/conf.d/99-pipewire-default.conf
