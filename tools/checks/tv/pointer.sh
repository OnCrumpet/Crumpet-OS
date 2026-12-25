# In apps that only know a mouse the arrows move a pointer. KWin allows that by what the home screen's
# desktop file asks for, and says nothing when it does not. Our own home screen ran earlier in this start.
moves_pointer() { local log; log=$(journalctl -b --no-pager -o cat _COMM=crumpet-home) && grep -F "KWin lets the arrows move a pointer" <<< "$log"; }
check "the arrows of a remote may move a pointer" moves_pointer
