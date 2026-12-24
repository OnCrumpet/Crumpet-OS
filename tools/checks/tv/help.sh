# Crumpet Help. Whether its answers are true is tested while it is built. In English, since its window
# is found by its name, and the device may speak another language by now.
as_user --unit=try-help --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-help
check "Crumpet Help opens a window" wait_for 60 has_window help
# It opens without them as well, but empty.
has_answers() { local log; log=$(journalctl -b --no-pager -o cat _SYSTEMD_USER_UNIT=try-help.service) && echo "$log" && ! grep -q "There are no answers" <<< "$log" && [ -s /usr/share/crumpet-home/help/answers/en.json ]; }
check "it has its answers" has_answers
sleep $((5 * slower))
echo "CHECK shot help"; sleep 8
systemctl --machine=crumpet@.host --user stop try-help
