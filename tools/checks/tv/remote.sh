# A phone as remote. What a phone may do is tested while it is built. Here it is whether KWin
# lets the program press keys, and whether it is there for a phone at all.
as_user --unit=try-remote crumpet-remote
check "Phone as remote opens a window" wait_for 60 has_window "phone as remote"
sleep $((5 * slower))
echo "CHECK shot remote"; sleep 8
may_press() { ! journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-remote.service | tee /dev/stderr | grep -q "does not let"; }
check "it may press keys" may_press
# Only while the code is on the screen, so with no other window in front.
phone_page() { curl -sf -m 5 "http://$(ip -4 -o addr show scope global | awk '{ sub("/.*", "", $4); print $4; exit }'):2468/" | grep '<title>'; }
gets_page() { wait_for 20 phone_page || { ip -4 -o addr; ss -ltnp; journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-remote.service; false; }; }
check "a phone gets its page" gets_page
systemctl --machine=crumpet@.host --user stop try-remote
