# Updates come by themselves, and what the system did by itself is told.
check "updates come by themselves" systemctl is-active crumpet-os-quiet.timer
check "news about the system is watched for" systemctl --machine=crumpet@.host --user is-active crumpet-os-tell.path
# As if a newer version had been tried and did not start: people are told, until they answer.
broken=$(bootctl -x)/EFI/Linux/crumpet-os_99999999+0-2.efi
echo broken > "$broken"
# Crumpet's own home screen has a place of its own for it. Bigscreen shows nothing by itself.
if [ "$edition" = tv ]; then
  as_user --wait crumpet-home-switch bigscreen
  check "Bigscreen is there for what is told" wait_for 90 bigscreen_up
  check "and has drawn" wait_for 60 own_shell bigscreen
fi
systemctl --machine=crumpet@.host --user restart crumpet-os-tell.service
case $edition in
  tv) check "going back a version is said on the screen" wait_for 60 has_window "Crumpet OS" ;;
  *) check "going back a version is said in a notification" wait_for 30 pgrep -u crumpet -x notify-send ;;
esac
sleep $((5 * slower))
echo "CHECK shot went-back"; sleep 8
if [ "$edition" = tv ]; then
  echo "CHECK key ret"
  check "OK on the remote is enough of an answer" wait_for 30 grep -qx failed-99999999 /var/home/crumpet/.local/state/crumpet-os/seen
fi
rm "$broken"
systemctl --machine=crumpet@.host --user stop crumpet-os-tell.service
[ "$edition" != tv ] || check "Crumpet's own home screen is back after that" to_own
