# Live TV. Linux has a pretend tuner of its own, vidtv, which sends one radio station, "Beethoven", with
# its guide. What the app does with pictures is not tried here.
live_home=/var/home/crumpet
live_kept=$live_home/.local/share/crumpet-live live_guide=$live_home/.cache/crumpet-live/guide.json
live_reads() { rm -f $live_guide; person crumpet-live --guide && grep -o "Ludwig van Beethoven[^\"]*" $live_guide; }
live_tuner() { modprobe -a dvb-vidtv-tuner dvb-vidtv-demod dvb-vidtv-bridge && wait_for 20 test -c /dev/dvb/adapter0/frontend0; }
# "Playing" only comes once mpv plays something of what was received.
live_plays() { bus --json=short get-property org.mpris.MediaPlayer2.crumpetlive /org/mpris/MediaPlayer2 org.mpris.MediaPlayer2.Player PlaybackStatus Metadata | tee /dev/stderr | tr -d '\n' | grep -q 'Playing.*Beethoven'; }
check "the guide of the aerial is fetched now and then" systemctl --machine=crumpet@.host --user is-active crumpet-live-guide.timer
check "Linux has its pretend TV tuner" live_tuner
# Looking through all frequencies takes minutes, so it is told where the station is.
person sh -c 'mkdir -p ~/.local/share/crumpet-live; echo "{\"channels\":[{\"system\":\"DVBT\",\"frequency\":474000000,\"width\":8000000,\"program\":2176,\"id\":\"65348.16513.2176\",\"name\":\"Beethoven\",\"radio\":true}]}" > ~/.local/share/crumpet-live/channels.json'
check "a person may use a TV tuner, and the guide comes from it" live_reads
as_user --unit=try-live --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-live
check "Live TV opens a window" wait_for 60 has_window live
check "it plays what the tuner receives" wait_for 60 live_plays
echo "CHECK shot live"; sleep 8
systemctl --machine=crumpet@.host --user stop try-live
rm -rf $live_kept $live_home/.cache/crumpet-live $live_home/.config/crumpet-live.conf
# The pretend tuner stays: taking it away crashed Linux 7.3.9 when that was tried.
