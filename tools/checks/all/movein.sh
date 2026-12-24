# Move in, on every edition. What it lets a device do is tested while it is built. Here it is
# whether it opens and listens, and only as long.
# In English, since its window is found by its name.
as_user --unit=try-movein --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-movein
check "Move in opens a window" wait_for 60 has_window "move in"
sleep $((5 * slower))
echo "CHECK shot movein"; sleep 8
listens() { wait_for 20 sh -c 'ss -ltn | grep -q ":2469 "' || { ip -4 -o addr; ss -ltnp; journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-movein.service; false; }; }
check "an old device can knock" listens
# No program here has anything to bring, so it is not even given the page.
own_page() { curl -s -m 5 "http://$(ip -4 -o addr show scope global | awk '{ sub("/.*", "", $4); print $4; exit }'):2469/"; }
own_is_refused() { local why=0; own_page || why=$?; echo "curl ended with $why" >&2; [ $why = 52 ] || [ $why = 56 ]; } # Connected, and hung up on.
check "it turns programs on this device away" own_is_refused
systemctl --machine=crumpet@.host --user stop try-movein
stops_listening() { local all; all=$(ss -ltn) && ! grep ":2469 " <<< "$all"; }
check "nothing listens after it is closed" wait_for 20 stops_listening
