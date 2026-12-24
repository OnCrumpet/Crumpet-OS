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
# Somebody's own changes can bring the packages anew.
check "and that stays so with newer packages" test -x /usr/lib/crumpet-os/tv-tiles -a -e /usr/share/libalpm/hooks/95-crumpet-tv-tiles.hook
