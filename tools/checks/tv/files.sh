# Crumpet Files. What it does to files is tested while it is built. Here it is what it needs from the system.
as_user --unit=try-files --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-files
check "Crumpet Files opens a window" wait_for 60 has_window files
sleep $((5 * slower))
echo "CHECK shot files"; sleep 8
systemctl --machine=crumpet@.host --user stop try-files
# A password it keeps is one that systemd gives back, and not to be read in what is stored.
keeps_a_password() {
  local sealed; sealed=$(printf 'a made-up one' | person systemd-creds --user --name=crumpet-files encrypt - -) && [ -n "$sealed" ] || return 1
  ! grep -qF 'a made-up one' <<< "$sealed" && ! base64 -d <<< "$sealed" | grep -qF 'a made-up one' || return 1
  [ "$(person systemd-creds --user --name=crumpet-files decrypt - - <<< "$sealed")" = 'a made-up one' ]
}
check "it can keep a password" keeps_a_password
check "KDE's part for shared folders is there" test -e /usr/lib/qt6/plugins/kf6/kio/smb.so
fuse_starts() { bus call org.kde.KIOFuse /org/kde/KIOFuse org.freedesktop.DBus.Peer Ping; }
check "apps can be shown files on the network" fuse_starts
