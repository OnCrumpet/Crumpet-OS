#!/bin/bash
# test-quiet.sh
# Checks when updates come by themselves, and what people are told about it, in seconds and without
# a virtual machine. The scripts are the real ones. The disk, the update server and systemd are made
# up, in a namespace of its own, so nothing on this machine changes. Needs root, jq and systemd.
set -uo pipefail
if [ "${1:-}" != inside ]; then exec unshare --mount --fork "$0" inside; fi
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'umount -R "$work" 2>/dev/null; rm -rf "$work"' EXIT
export WORK=$work HOME=$work/home; mkdir "$work"/{bin,boot,lib,home,own}
mkdir -p "$work/boot/EFI/Linux" /run/crumpet-os /var/lib/crumpet-os
for place in /run/crumpet-os /var/lib/crumpet-os; do mount -t tmpfs none $place; done
mkdir -p /var/lib/crumpet-os/settings

# What the scripts call. A service runs at once, by whoever asks.
stub() { cat > "$work/bin/$1"; chmod +x "$work/bin/$1"; }
stub bootctl <<< $'#!/bin/bash\necho "$WORK/boot"'
stub busctl <<< $'#!/bin/bash\necho "u $(cat "$WORK/metered")"'
stub systemd-ac-power <<< $'#!/bin/bash\n[ ! -e "$WORK/battery" ]'
stub systemd-sysupdate <<< $'#!/bin/bash\necho asked >> "$WORK/asked"\n[ ! -e "$WORK/offline" ] || exit 1\ncat "$WORK/server"'
stub systemctl <<'S'
#!/bin/bash
unit=${*: -1}
case $* in
  list-units*) ;;
  *crumpet-os-install.service) echo installed >> "$WORK/installs"; [ ! -e "$WORK/cannot" ] ;;
  *start*crumpet-os-again@changes.service) echo asked >> "$WORK/pin"; "$WORK/lib/updater" again changes ;;
  *start*crumpet-os-automatic@*) unit=${unit#*@}; "$WORK/lib/updater" automatic "${unit%.service}" ;;
  *start*) unit=${unit#crumpet-os-}; "$WORK/lib/updater" "${unit%.service}" ;;
esac
S
export PATH=$work/bin:$PATH
for script in updater quiet spare; do
  sed "s,/usr/lib/crumpet-os,$work/lib,g; s,/usr/lib/systemd/systemd-sysupdate,systemd-sysupdate,
    s,/usr/lib/os-release,$work/os-release,; s,/proc/asound,$work/asound,; s,/dev/disk,$work/disk," \
    "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$work/lib/$script"
done
printf '#!/bin/bash\n[ -e "$WORK/trial" ]\n' > "$work/lib/on-trial"
chmod +x "$work"/lib/*
update() { "$top/mkosi.extra/usr/bin/crumpet-os-update" "$@"; }

failed=0
is() { if [ "$2" = "$3" ]; then echo "ok    $1"; else echo "FAIL  $1: $2, not $3"; failed=1; fi; }
# device VERSION [START FILE...]: a device that runs VERSION, with these on its start partition.
device() {
  rm -rf "$work"/boot/EFI/Linux/* "$work"/{asked,installs,pin,disk,offline,cannot,battery,trial,asound} "$work"/lib/own \
    "$work"/home/.local /var/lib/crumpet-os/{looked,quiet-tried,held-back,settings/automatic,tested}
  echo "IMAGE_VERSION=$1" > "$work/os-release"; echo 4 > "$work/metered"; server 2
  for file in "$1" "${@:2}"; do echo start > "$work/boot/EFI/Linux/crumpet-os_$file.efi"; done
}
# start_file NAME [LINE]: a real one, as far as the updater looks: which version it starts, and LINE.
start_file() {
  mkdir -p "$work/disk/by-partlabel"; touch "$work/disk/by-partlabel/crumpet-os_${1%%+*}"
  python3 - "$work/boot/EFI/Linux/crumpet-os_$1.efi" "$(printf 'IMAGE_VERSION=%s\n%s\n' "${1%%+*}" "${2:-}")" <<'P'
import struct, sys
text = sys.argv[2].encode()
sections = [(b".text", b"x" * 700), (b".osrel", text), (b".linux", b"y" * 900)]
out = bytearray(b"MZ".ljust(60, b"\0") + struct.pack("<I", 128)).ljust(128, b"\0")
out += b"PE\0\0" + struct.pack("<HHIIIHH", 0x8664, len(sections), 0, 0, 0, 240, 0) + bytes(240)
place, data = 1024, b""
for name, content in sections:
    out += struct.pack("<8sIIIIIIHHI", name, len(content), 0x1000, -(-len(content) // 512) * 512, place + len(data), 0, 0, 0, 0, 0)
    data += content.ljust(-(-len(content) // 512) * 512, b"\0")
open(sys.argv[1], "wb").write(out.ljust(1024, b"\0") + data)
P
}
files() { (cd "$work/boot/EFI/Linux" && echo *) | sed 's/crumpet-os_//g; s/\.efi//g'; }
# A version with changes is only kept beside the tested one it was made from.
beside() { device "$@"; mkdir -p /var/lib/crumpet-os/tested; }
own() { mkdir -p "$work/lib/own"; echo "$1" > "$work/lib/own/base"; printf '%s\n' "${@:2}" > "$work/lib/own/packages"; }
server() { if [ -n "$1" ]; then echo "{\"available\":\"$1\"}"; else echo '{"available":null}'; fi > "$work/server"; }
quiet() { "$work/lib/quiet" > "$work/said" 2>&1; }
start() { "$work/lib/updater" "$@" 2> /dev/null; }
count() { cat "$work/$1" 2>/dev/null | wc -l; }
later() { # HOURS: that much time goes by.
  local by=$(($1 * 3600)) file=/var/lib/crumpet-os/looked
  jq -c ".at -= $by | .since -= $by" $file > $file.new; mv $file.new $file
  [ ! -e /var/lib/crumpet-os/quiet-tried ] || awk -v by=$by '{print $1, $2 - by}' /var/lib/crumpet-os/quiet-tried > "$work/tried"
  [ ! -e "$work/tried" ] || mv "$work/tried" /var/lib/crumpet-os/quiet-tried
}
waits() { quiet; is "$1" "$(count installs)" 0; [ -z "${2:-}" ] || is "  and says why" "$(grep -c "$2" "$work/said")" 1; }
status() { update status | jq -r ".$1"; }

device 1; quiet
is "a new version is installed" "$(count installs)" 1
is "when it looked is kept" "$(status '| (now - .looked) < 60')" true
device 1; server ""; quiet; quiet; quiet
is "nothing new: nothing is installed" "$(count installs)" 0
is "it asks only once a day" "$(count asked)" 1
later 21; server 2; quiet
is "a day later it asks again" "$(count asked) $(count installs)" "2 1"
device 1; touch "$work/offline"; quiet; rm "$work/offline"; quiet
is "without a network it tries again an hour later" "$(count installs)" 1
device 1; touch "$work/cannot"; quiet; quiet; later 2; quiet
is "what cannot be installed is not downloaded every hour" "$(count installs)" 1
later 21; quiet; is "  but once a day" "$(count installs)" 2
server 3; later 21; quiet; is "  and a newer one is tried" "$(count installs)" 3

device 1; echo 1 > "$work/metered"; waits "a metered network is left alone" metered
echo 3 > "$work/metered"; waits "so is one that is probably metered"
echo 4 > "$work/metered"; quiet; is "  until there is another" "$(count installs)" 1
device 1; touch "$work/battery"; waits "nothing on the battery" battery
device 1; mkdir -p "$work/asound/card0/pcm0p/sub0"; echo "state: RUNNING" > "$work/asound/card0/pcm0p/sub0/status"
waits "a film is not disturbed" playing
echo closed > "$work/asound/card0/pcm0p/sub0/status"; quiet; is "  and afterwards it comes" "$(count installs)" 1
device 1; echo "state: RUNNING" | install -D /dev/stdin "$work/asound/card0/pcm0p/sub0/status"
quiet; later 73; quiet; is "after three days of playing it comes anyway" "$(count installs)" 1
device 1; touch "$work/trial"; waits "nothing during a trial"
device 1 2+2-0; server 3; waits "nothing while a version waits for a restart" "ready for the next restart"
device 1.1; own 1; touch "$work/lib/own/newest"; waits "nothing by itself on Arch's newest" newest
device 1.1; own 1 htop; quiet; is "added packages do not stop it" "$(count installs)" 1
held() { echo '{"running":"1.1","version":"2","why":"no"}' > /var/lib/crumpet-os/held-back; }
device 1.1; own 1 htop; held; waits "a version that does not fit is not tried again" "does not fit"
touch -d "8 days ago" /var/lib/crumpet-os/held-back; quiet; is "  for a week" "$(count installs)" 1
device 1.1; own 1 htop; held; server 3; quiet; is "  but the next version is" "$(count installs)" 1

device 1; is "updates come by themselves unless told otherwise" "$(status automatic)" install
update automatic look; quiet
is "look: it only looks" "$(count asked) $(count installs) $(status newest_seen)" "1 0 2"
update automatic off; later 21; quiet; is "off: it does not even look" "$(count asked)" 1
is "off is in the status" "$(status automatic)" off
update automatic sometimes 2> /dev/null; is "nothing else can be chosen" "$? $(status automatic)" "2 off"
echo nonsense > /var/lib/crumpet-os/settings/automatic; is "nonsense counts as not chosen" "$(status automatic)" install

device 1; is "a device where nothing happened says nothing" "$(status news)" null
device 1 2+0-2; is "went back by itself" "$(status news.kind) $(status news.version)" "failed 2"
is "  in plain words" "$(status news.title)" "This device went back to version 1"
quiet; is "  and the version that failed is not news" "$(status newest_seen)" null
touch "$work/trial"; is "  nothing is said during a trial" "$(status news)" null; rm "$work/trial"
update seen failed-2; is "  once read, it is not said again" "$(status news)" null
beside 1 2+0-2; update seen failed-1; is "  only what was read is left out" "$(status news.id)" failed-2
beside 1 1.1+0-2; is "a change that did not work" "$(status news.text | grep -c "last change")" 1
device 1 2+0-0; is "a person went back" "$(status news.kind) $(status news.title)" "went_back This device is back on version 1"
rm "$work"/boot/EFI/Linux/*; echo s > "$work/boot/EFI/Linux/crumpet-os_2+0-0.efi"; echo s > "$work/boot/EFI/Linux/crumpet-os_1.efi"
echo IMAGE_VERSION=2 > "$work/os-release"; is "  not before the restart" "$(status news) $(status waiting)" "null 1"
beside 1 1.1+0-0; is "back to the tested system" "$(status news.title)" "This is the tested system again"
device 1.1; own 1 htop sl; held
is "a package holds an update back" "$(status news.text)" \
  "Version 2 does not go together with htop, sl. Until that is taken away, this device gets no fixes."
update seen held_back-2; is "  once read, it stays in the status" "$(status news) $(status held_back.version)" "null 2"

device 1; start_file 2+0-0; update again
is "a version that was left gets new tries" "$? $(files) $(count pin)" "0 1 2+2-0 0"
device 3.1; start_file 3.2+0-0; update again
is "  also when its number looks like one with changes" "$? $(files) $(count pin)" "0 3.1 3.2+2-0 0"
beside 1; start_file 1.1+0-0 CRUMPET_CHANGED=yes; start again
is "one with changes does not come back without the PIN" "$? $(files)" "1 1.1+0-0 1"
update again; is "  and does with it" "$? $(files) $(count pin)" "0 1.1+2-0 1 1"
beside 1 1.1+0-0; start again; is "nor does one that says nothing about itself" "$? $(files)" "1 1.1+0-0 1"
beside 1; rm "$work"/boot/EFI/Linux/*; own 1 htop; echo IMAGE_VERSION=1.1 > "$work/os-release"
echo s > "$work/boot/EFI/Linux/crumpet-os_1.efi"; start_file 1.1+0-0 CRUMPET_CHANGED=yes; start again
is "undoing to go back from one takes the PIN too" "$? $(files)" "1 1.1+0-0 1"
update again; is "  and works with it" "$? $(files) $(count pin)" "0 1.1 1 1"

mkdir -p /var/lib/crumpet-os/protection; touch /var/lib/crumpet-os/protection/switched-off
device 1 2+0-2; is "a PIN that was switched off is told first" "$(status news.kind)" pin_off
update seen "$(status news.id)"; is "  once, and then what else there is" "$(status news.kind) $(status news_after)" "failed null"
touch -d "40 days ago" /var/lib/crumpet-os/protection/switched-off
is "  also when the device was off for weeks" "$(status news.kind)" pin_off
echo ask > /var/lib/crumpet-os/protection/mode; is "  and not when there is a new one" "$(status news.kind)" failed
rm /var/lib/crumpet-os/protection/mode
device 1; start_file 1.1+0-0 "PRETTY_NAME=\"Crumpet OS 1 with your changes\""; is "changes from before they said so are known too" "$(status left_changed)" true
rm /var/lib/crumpet-os/protection/switched-off

echo "why it failed" > /run/crumpet-os/error; status news > /dev/null
is "asking for the status leaves an error for whoever waits for it" "$(cat /run/crumpet-os/error 2>/dev/null)" "why it failed"

[ $failed = 0 ] && echo "All as it should be." || echo "Something failed."
exit $failed
