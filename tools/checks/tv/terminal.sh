check "a terminal is there for those who want one" test -e /usr/share/applications/org.kde.konsole.desktop
check "tools for programmers have no tiles" bash -c '! grep -L "^NoDisplay=true" /usr/share/applications/{assistant,designer,linguist,qdbusviewer,qv4l2,qvidcap,lstopo}.desktop 2>/dev/null | grep .'
