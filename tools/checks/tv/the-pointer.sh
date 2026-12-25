# Named to come after remote.sh: that one needs its app in front, and Bigscreen may still be drawing
# when this one ends.
# In apps that only know a mouse the arrows move a pointer. KWin allows that by what the home screen's
# desktop file asks for, and says nothing when it does not. The home screen's own words are in the
# file that SDDM starts anew with each session, and not in the journal.
session_log=/var/home/crumpet/.local/share/sddm/wayland-session.log
moves_pointer() { grep -F "KWin lets the arrows move a pointer" "$session_log" || { tail -n 20 "$session_log"; false; }; }
check "the arrows of a remote may move a pointer" wait_for 30 moves_pointer
