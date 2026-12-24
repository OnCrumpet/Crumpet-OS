# Asked for the shell itself, so it is known whether the person in front of it may.
may() { pkcheck --action-id "org.freedesktop.Flatpak.$1" --process "$(pgrep -u crumpet -x plasmashell | head -1)"; }
check "apps from Flathub can be added" may app-install
check "apps from Flathub can be taken away" may app-uninstall
