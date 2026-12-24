# Between the first setup and the home screen the screen was black for seconds.
kept() { journalctl -b -u crumpet-setup-keep.service -o cat | grep "The last page stayed for"; }
check "the setup's last page stays until the home screen starts" kept
