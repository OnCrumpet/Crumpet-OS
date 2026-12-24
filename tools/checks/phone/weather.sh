# Our weather app, in Plasma Mobile. No place is chosen, so nobody is asked for a forecast.
as_user --unit=try-weather crumpet-weather
check "Weather opens a window" wait_for 60 has_window weather
sleep $((5 * slower))
echo "CHECK shot weather"; sleep 8
systemctl --machine=crumpet@.host --user stop try-weather
# What our own home screen asks for the weather under the time. Without a place it is empty.
glance() { is "$(person busctl --user call io.github.oncrumpet.clock /io/github/oncrumpet/clock io.github.oncrumpet.clock Glance)" 's ""'; }
check "the home screen can ask for the weather" wait_for 20 glance
person systemctl --user stop crumpet-clock.service
