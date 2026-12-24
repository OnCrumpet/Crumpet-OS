# Asked for the shell itself, so it is known whether the person in front of it may.
may() { pkcheck --action-id "org.freedesktop.Flatpak.$1" --process "$(pgrep -u crumpet -x plasmashell | head -1)"; }
check "apps from Flathub can be added" may app-install
check "apps from Flathub can be taken away" may app-uninstall
check "most apps can bring what they need to run" may runtime-install
check "that can be taken away too" may runtime-uninstall
# Nothing here sets it up: Arch's package brings it.
check "Flathub is where apps come from" bash -c "flatpak remotes --system --columns=name,url | grep -E '^flathub\s+https://dl.flathub.org/'"
