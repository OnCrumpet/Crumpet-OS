# docs/PRIVACY.md and Settings > Privacy name whom the system asks by itself.
asks_arch_for_internet() {
  is "$(busctl get-property org.freedesktop.NetworkManager /org/freedesktop/NetworkManager \
    org.freedesktop.NetworkManager ConnectivityCheckUri)" 's "http://ping.archlinux.org/nm-check.txt"'
}
# The first is for servers that a file in the image names. They would come before the volunteers'.
asks_volunteers_for_the_time() {
  is "$(timedatectl show-timesync --property=SystemNTPServers --property=FallbackNTPServers)" \
    $'SystemNTPServers=\nFallbackNTPServers=0.arch.pool.ntp.org 1.arch.pool.ntp.org 2.arch.pool.ntp.org 3.arch.pool.ntp.org'
}
check "only Arch Linux is asked whether there is internet" asks_arch_for_internet
check "volunteers' servers are asked for the time" asks_volunteers_for_the_time
