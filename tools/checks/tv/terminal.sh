entries=/usr/share/applications
check "a terminal is there for those who want one" test -e $entries/org.kde.konsole.desktop
# Children could press it while the home screen is still on its way.
no_keys_for_it() { ! grep -H X-KDE-Shortcuts $entries/org.kde.konsole.desktop && [ ! -e /usr/share/kglobalaccel/org.kde.konsole.desktop ]; }
check "no keys open the terminal" no_keys_for_it
# One that is missing here has a new name, and then a tile again.
no_tiles() {
  local app bad=0
  for app in assistant designer linguist qdbusviewer qv4l2 qvidcap lstopo org.kde.kdeconnect.nonplasma org.kde.kdeconnect.sms; do
    grep -q '^NoDisplay=true' $entries/$app.desktop || { echo "$app has a tile or another name"; bad=1; }
  done
  return $bad
}
check "tools for programmers have no tiles" no_tiles
# Somebody's own changes can bring the packages anew. What pacman then runs, on a copy as they come.
stays_so() {
  local new; new=$(mktemp -d)
  mkdir -p "$new$entries" "$new/usr/share/kglobalaccel"
  printf '[Desktop Entry]\nExec=konsole\nX-KDE-Shortcuts=Ctrl+Alt+T\n' | tee "$new$entries/org.kde.konsole.desktop" > "$new/usr/share/kglobalaccel/org.kde.konsole.desktop"
  "$(sed -n 's/^Exec = //p' /usr/share/libalpm/hooks/95-crumpet-tv-tiles.hook)" "$new" || return
  ! grep -r X-KDE-Shortcuts "$new"
}
check "and that stays so with newer packages" stays_so
# A name that is wrong in either file, and Konsole quietly takes its own small letters.
large_letters() {
  local profile; profile=$(kreadconfig6 --file /etc/xdg/konsolerc --group 'Desktop Entry' --key DefaultProfile)
  local font; font=$(kreadconfig6 --file "/usr/share/konsole/$profile" --group Appearance --key Font | sed -n 's/^\([^,]*\),16,.*/\1/p')
  [ -n "$font" ] && fc-list : family | grep -qx "$font"
}
check "its letters can be read from a sofa" large_letters
# As the session itself puts its folders together.
has_colours() {
  local dirs; dirs=$(unset XDG_CONFIG_DIRS; eval "$(grep '^export XDG_CONFIG_DIRS=' /usr/bin/crumpet-tv-session)"; echo "$XDG_CONFIG_DIRS")
  [ -n "$(XDG_CONFIG_HOME=/nowhere XDG_CONFIG_DIRS=$dirs kreadconfig6 --file kdeglobals --group Colors:Button --key ForegroundNormal)" ]
}
check "KDE's apps have colours on the TV's home screen" has_colours
