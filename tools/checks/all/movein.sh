# Move in, on every edition. What it lets a device do is tested while it is built. Here it is
# whether it opens, gives an old device its page, and listens only as long.
# In English, since its window is found by its name.
as_user --unit=try-movein --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-movein
check "Move in opens a window" wait_for 60 has_window "move in"
sleep $((5 * slower))
echo "CHECK shot movein"; sleep 8
# An old device next to this one, played by a network of its own on a wire that leads only here.
own=$(ip -4 -o addr show scope global | awk '{ sub("/.*", "", $4); print $4; exit }')
near=${own%.*}.$((${own##*.} == 77 ? 78 : 77))
ip netns add movein
ip link add movein0 type veth peer name movein1 netns movein
ip link set movein0 up
ip route add "$near" dev movein0
ip -n movein addr add "$near/24" dev movein1
ip -n movein link set movein1 up
movein_page() { ip netns exec movein curl -s -m 5 "http://$own:2469/" | tee /dev/stderr | grep '<title>Move in'; }
gets_movein() { wait_for 20 movein_page || { ip -4 -o addr; ss -ltnp; journalctl -b --no-pager _SYSTEMD_USER_UNIT=try-movein.service; false; }; }
check "an old device gets its page" gets_movein
ip netns del movein
# No program here has anything to bring, so it is not even given the page.
own_page() { curl -s -m 5 "http://$own:2469/"; }
own_is_refused() { local why=0; own_page || why=$?; echo "curl ended with $why" >&2; [ $why = 52 ] || [ $why = 56 ]; } # Connected, and hung up on.
check "it turns programs on this device away" own_is_refused
systemctl --machine=crumpet@.host --user stop try-movein
stops_listening() { local all; all=$(ss -ltn) && ! grep ":2469 " <<< "$all"; }
check "nothing listens after it is closed" wait_for 20 stops_listening
