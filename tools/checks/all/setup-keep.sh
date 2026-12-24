# Between the first setup and the home screen the screen was black for seconds.
kept() { journalctl -b -u crumpet-setup-keep.service -o cat | tee /dev/stderr | grep "The last page stayed for .* seconds\.$" | grep -v " 0\.0 "; }
covered() { journalctl -b -o cat | grep -x "The last page is under the windows\."; }
check "the setup's last page stays until the home screen starts" kept
check "and goes on under what is drawn first" covered
