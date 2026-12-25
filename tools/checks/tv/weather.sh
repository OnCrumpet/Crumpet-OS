# Weather and clock, while Bigscreen is there. No place is chosen, so nothing asks for a forecast.
clock() { person busctl --user call io.github.oncrumpet.clock /io/github/oncrumpet/clock io.github.oncrumpet.clock "$@"; }
in_state() { clock State | tee /dev/stderr | grep -qF "$1"; }
clock_runs() { person systemctl --user is-active crumpet-clock.service; }
app_rings() { pgrep -u crumpet -f 'crumpet-weather --ringing'; }
no_app() { ! app_rings; }
# There is no sound card here, but the sound server takes it all the same.
sounds() { person pactl list sink-inputs | tee /dev/stderr | grep -q 'media.name = "Alarm"'; }
# The sound server has to have answered: no answer is not silence.
silent() { local heard; heard=$(person pactl list sink-inputs) && ! grep -q 'media.name = "Alarm"' <<<"$heard"; }
check "a timer can be started" clock Time i 1
check "it rings" wait_for 20 in_state '\"ringing\":[{'
check "it is heard" wait_for 20 sounds
check "the app opens for it, as Bigscreen shows nothing" wait_for 30 app_rings
sleep $((8 * slower))
echo "CHECK shot timer"; sleep 8
check "it can be ended" clock Stop
check "and nothing rings any more" in_state '\"ringing\":[]'
check "nor is anything heard" wait_for 10 silent
# The app that the clock opened belongs to its service, and ends with it.
person systemctl --user stop crumpet-clock.service
check "the app is closed again" wait_for 20 no_app
# The same with the app open already: it has to show it too. OK ends it.
as_user --unit=try-weather crumpet-weather
check "Weather and clock opens a window" wait_for 60 has_window weather
echo "CHECK shot weather"; sleep 8
clock Time i 1
check "it rings while the app is open" wait_for 20 in_state '\"ringing\":[{'
sleep $((8 * slower))
echo "CHECK shot timer-in-app"; sleep 8
echo "CHECK key ret"
check "OK on the remote ends it" wait_for 10 in_state '\"ringing\":[]'
systemctl --machine=crumpet@.host --user stop try-weather
# On a device that was restarted, nothing but this service asks for the timers from before.
clock Time i 3600
person systemctl --user stop crumpet-clock.service
person systemctl --user start crumpet-clock-early.service
check "the clock starts for a timer from before" wait_for 20 clock_runs
check "and the timer is still there" in_state '\"seconds\":3600'
starts_early() { person systemctl --user show -P Wants graphical-session.target | tee /dev/stderr | grep -q crumpet-clock-early.service; }
check "without anybody asking" starts_early
for id in $(clock State | grep -oE '\\"id\\":[0-9]+' | grep -oE '[0-9]+'); do clock Remove i "$id"; done
check "no timer is left" in_state '\"timers\":[]'
# Crumpet's own home screen shows it by itself, over an app.
as_user --wait crumpet-home-switch crumpet
check "Crumpet's own home screen is there for the timer" wait_for 90 own_home
as_user --unit=try-under crumpet-market
check "an app is open on it" wait_for 90 has_window market
sleep $((10 * slower))
clock Time i 1
check "it rings there" wait_for 20 in_state '\"ringing\":[{'
sleep $((8 * slower))
echo "CHECK shot timer-own-home"; sleep 8
check "the app stays closed, as the home screen shows it" no_app
echo "CHECK key ret"
check "OK on the remote ends it there" wait_for 10 in_state '\"ringing\":[]'
systemctl --machine=crumpet@.host --user stop try-under
as_user --wait crumpet-home-switch bigscreen
check "Bigscreen is back after the timer" wait_for 90 shell_up
sleep 20
