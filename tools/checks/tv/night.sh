# "Softer loud sounds" and the magnifier, as the home screen uses them.
evens() { person pw-link -l | tee /dev/stderr | grep -q "crumpet-night:playback"; }
# An answer is needed: one that does not come is not "nothing there".
evens_no_more() { local links; links=$(person pw-link -l) && ! grep -q crumpet-night <<<"$links"; }
head -c 20000000 /dev/zero > /tmp/quiet.raw; chmod a+r /tmp/quiet.raw
as_user --unit=try-plays pw-cat --playback --raw --rate=48000 --channels=2 --format=s16 /tmp/quiet.raw
check "what makes loud sounds softer starts" person systemctl --user start crumpet-night-sound.service
check "what plays goes through it" wait_for 20 evens
runs_on() { [ "$(person systemctl --user show -P ActiveState crumpet-night-sound.service)" = active ] && [ "$(person systemctl --user show -P NRestarts crumpet-night-sound.service)" = 0 ]; }
check "it goes on" runs_on
# The volume has to stay that of the TV.
own_output() { local name; name=$(person pactl get-default-sink) && [ -n "$name" ] && [ "$name" != crumpet-night ]; }
check "the output is still the same" own_output
person systemctl --user stop crumpet-night-sound.service
check "and it is gone when it is switched off" wait_for 20 evens_no_more
systemctl --machine=crumpet@.host --user stop try-plays
rm -f /tmp/quiet.raw

check "Crumpet's own home screen is there for the magnifier" to_own
enlarges() { person busctl --user call org.kde.kglobalaccel /component/kwin org.kde.kglobalaccel.Component invokeShortcut s "$1"; }
enlarged() { person busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects supportInformation s zoom | tee /dev/stderr | grep -qE "targetZoom: $1\\\\n"; }
check "the magnifier is there, and off" wait_for 20 enlarged 1
enlarges view_zoom_in; enlarges view_zoom_in
check "two steps make everything twice as large" wait_for 10 enlarged '(2(\.0+[0-9]*)?|1\.99+[0-9]*)'
sleep $((3 * slower))
echo "CHECK shot magnified"; sleep 8
enlarges view_actual_size
check "and it is off again" wait_for 10 enlarged 1
