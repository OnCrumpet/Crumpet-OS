# Weather and clock, while Bigscreen is there. No place is chosen, so nothing asks for a forecast.
clock() { person busctl --user call io.github.oncrumpet.clock /io/github/oncrumpet/clock io.github.oncrumpet.clock "$@"; }
in_state() { clock State | tee /dev/stderr | grep -qF "$1"; }
clock_runs() { person systemctl --user is-active crumpet-clock.service; }
app_rings() { pgrep -u crumpet -f 'crumpet-weather --ringing'; }
no_app() { ! app_rings; }
as_user --unit=try-weather --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-weather
check "Weather and clock opens a window" wait_for 60 has_window weather
echo "CHECK shot weather"; sleep 8
systemctl --machine=crumpet@.host --user stop try-weather
check "a timer can be started" clock Time i 1
check "it rings" wait_for 20 in_state '\"ringing\":[{'
check "the app opens for it, as Bigscreen shows nothing" wait_for 30 app_rings
sleep $((8 * slower))
echo "CHECK shot timer"; sleep 8
check "it can be ended" clock Stop
check "and nothing rings any more" in_state '\"ringing\":[]'
# On a device that was restarted, nothing but this service asks for the timers from before.
clock Time i 3600
person systemctl --user stop crumpet-clock.service
person systemctl --user start graphical-session.target crumpet-clock-early.service
check "timers go on after a restart" wait_for 20 clock_runs
starts_early() { person systemctl --user show -P Wants graphical-session.target | tee /dev/stderr | grep -q crumpet-clock-early.service; }
check "without anybody asking" starts_early
person pkill -f 'crumpet-weather --ringing'
check "the app is closed again" wait_for 20 no_app
clock Remove i 2
