# docs/PRIVACY.md and the TV's settings name whom the system asks by itself.
asks_arch_for_internet() {
  local answer
  answer=$(busctl get-property org.freedesktop.NetworkManager /org/freedesktop/NetworkManager \
    org.freedesktop.NetworkManager ConnectivityCheckUri) || return
  [ "$answer" = 's "http://ping.archlinux.org/nm-check.txt"' ]
}
asks_volunteers_for_the_time() {
  local answer
  answer=$(timedatectl show-timesync --property=FallbackNTPServers --value) || return
  [ "$answer" = "0.arch.pool.ntp.org 1.arch.pool.ntp.org 2.arch.pool.ntp.org 3.arch.pool.ntp.org" ]
}
check "only Arch Linux is asked whether there is internet" asks_arch_for_internet
check "volunteers' servers are asked for the time" asks_volunteers_for_the_time
