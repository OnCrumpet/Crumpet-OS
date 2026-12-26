# Between the first setup and the home screen the screen was black for seconds.
kept() { journalctl -b -u crumpet-setup-keep.service -o cat | tee /dev/stderr | grep "The last page stayed for .* seconds\.$" | grep -v " 0\.0 "; }
covered() { journalctl -b -o cat | grep -x "The last page is under the windows\."; }
check "the setup's last page stays until the home screen starts" kept
# Or it is seen again whenever the device is turned off that day.
# Without the unit's name, which the journal may not find out any more as the program ends right after this line.
wiped() { journalctl -b -o cat | grep -x "The last page is wiped\."; }
check "and goes on under what is drawn first" covered
check "and is not kept for when the device is turned off" wait_for 60 wiped
