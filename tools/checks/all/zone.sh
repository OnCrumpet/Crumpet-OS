# Every app from Flathub showed the time in UTC. Flatpak itself needs an app for an answer, and there
# is none here, so this asks for what it reads.
zone_was=$(timedatectl show -p Timezone --value)
named_zone() { local now; now=$(cat /etc/timezone); echo "$now"; [ -n "$now" ] && [ "$now" = "$1" ]; }
new_zone() { person timedatectl set-timezone "$1" && wait_for 10 named_zone "$1"; }
check "apps are told the time zone" wait_for 10 named_zone "$zone_was"
check "and a new one at once" new_zone Asia/Tokyo
check "also one with a longer name" new_zone America/Argentina/Ushuaia
check "and the one from before again" new_zone "$zone_was"
