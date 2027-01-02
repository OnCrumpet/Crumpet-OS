#!/bin/bash
# test-quiet.sh
# Checks what the updater decides, when updates come by themselves, and what people are told about it,
# in seconds and without a virtual machine. The scripts are the real ones. The disk, the update server and systemd are made
# up, in a namespace of its own, so nothing on this machine changes. Needs root, jq and systemd.
set -uo pipefail
if [ "${1:-}" != inside ]; then exec unshare --mount --fork "$0" inside; fi
top=$(dirname "$(dirname "$(readlink -f "$0")")")
work=$(mktemp -d); trap 'umount -R "$work" 2>/dev/null; rm -rf "$work"' EXIT
export WORK=$work HOME=$work/home; mkdir "$work"/{bin,boot,lib,home,own}
mkdir -p "$work/boot/EFI/Linux" /run/crumpet-os /var/lib/crumpet-os
for place in /run/crumpet-os /var/lib/crumpet-os; do mount -t tmpfs -o size=64m none $place; done
mkdir -p /var/lib/crumpet-os/settings

# What the scripts call. A service runs at once, by whoever asks.
stub() { cat > "$work/bin/$1"; chmod +x "$work/bin/$1"; }
stub bootctl <<< $'#!/bin/bash\necho "$WORK/boot"'
stub busctl <<< $'#!/bin/bash\necho "u $(cat "$WORK/metered")"'
stub systemd-ac-power <<< $'#!/bin/bash\n[ ! -e "$WORK/battery" ]'
stub systemd-sysupdate <<'S'
#!/bin/bash
case $* in
  *check-new) echo asked >> "$WORK/asked"; [ ! -e "$WORK/silent" ] || sleep 30; [ ! -e "$WORK/offline" ] || exit 1; cat "$WORK/server" ;;
  *vacuum) ;;
  *) echo "$*" >> "$WORK/updates"; exit 1 ;;
esac
S
stub timeout <<< $'#!/bin/bash\nshift; exec /usr/bin/timeout 1 "$@"' # Nobody waits for 50 seconds here.
# A disk with the running system on its second partition, and the other one on its third.
stub findmnt <<< $'#!/bin/bash\necho /dev/fake2'
stub lsblk <<< $'#!/bin/bash\ncase $* in *DISC-MAX*) cat "$WORK/discard" ;; *) echo fake ;; esac'
echo 2147450880 > "$work/discard"
stub sfdisk <<'S'
#!/bin/bash
read -r type label < "$WORK/partition"
case $* in
  "--part-type /dev/fake 2") echo ROOT ;;
  "--part-label /dev/fake 3") echo "$label" ;;
  *--part-label*) echo "$type ${*: -1}" > "$WORK/partition" ;;
  *"-N 3 /dev/fake") read -r line; [[ $line =~ ^type=(.*),\ name=(.*)$ ]] && echo "${BASH_REMATCH[1]} ${BASH_REMATCH[2]}" > "$WORK/partition" ;;
  --json*) printf '{"partitiontable":{"partitions":[{"node":"/dev/fake2","type":"ROOT","name":"crumpet-os_x","size":9},{"node":"%s","type":"%s","name":"%s","size":9}%s]}}' "$WORK/fake3" "$type" "$label" "$(cat "$WORK/other" 2>/dev/null)" ;;
esac
S
mkdir -p "$work"/sys/{fake2,fake3}; echo 2 > "$work/sys/fake2/partition"; echo 3 > "$work/sys/fake3/partition"
truncate -s 1M "$work/loop"; loop=$(losetup -f --show "$work/loop" 2>/dev/null) && ln -s "$loop" "$work/fake3"
trap '[ -z "$loop" ] || losetup -d "$loop"; umount -R "$work" 2>/dev/null; rm -rf "$work"' EXIT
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
for script in updater quiet spare keep; do
  sed "s,/usr/lib/crumpet-os,$work/lib,g; s,/usr/lib/systemd/systemd-sysupdate,systemd-sysupdate,
    s,/usr/lib/os-release,$work/os-release,; s,/proc/asound,$work/asound,; s,/dev/disk,$work/disk,
    s,/sys/class/block,$work/sys," \
    "$top/mkosi.extra/usr/lib/crumpet-os/$script" > "$work/lib/$script"
done
printf '#!/bin/bash\n[ -e "$WORK/trial" ]\n' > "$work/lib/on-trial"
printf '#!/bin/bash\n[ "$*" = "ask own" ] && cat "$WORK/trust"\n' > "$work/lib/secure-start"; echo off > "$work/trust" # or "trusted", or "code 1234"
chmod +x "$work"/lib/*
update() { "$top/mkosi.extra/usr/bin/crumpet-os-update" "$@"; }

failed=0
is() { if [ "$2" = "$3" ]; then echo "ok    $1"; else echo "FAIL  $1: $2, not $3"; failed=1; fi; }
# device VERSION [START FILE...]: a device that runs VERSION, with these on its start partition.
device() {
  rm -rf "$work"/boot/EFI/Linux/* "$work"/{asked,installs,pin,disk,silent,updates,offline,cannot,battery,trial,asound} "$work"/lib/own \
    "$work"/home/.local /var/lib/crumpet-os/{looked,quiet-tried,held-back,settings/automatic,tested,work} /run/crumpet-os/{looked,quiet-tried}
  echo "ROOT _empty" > "$work/partition"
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

device 1.1 2.6+0-2; own 1 htop; start_file 2.6+0-2 $'CRUMPET_BASE=2\nCRUMPET_CHANGED=yes'
quiet; is "with changes: a version that failed is not made again" "$(status newest_seen) $(count installs)" "null 0"
server 3; later 21; quiet; is "  and the next one is" "$(count installs)" 1
device 1.1; own 1 htop; start_file 2.6+0-0 $'CRUMPET_BASE=2\nCRUMPET_CHANGED=yes'
quiet; is "  nor is one that was left" "$(count installs)" 0
device 1.1; own 1 htop; start_file 2.1+2-0 $'CRUMPET_BASE=2\nCRUMPET_CHANGED=yes'
update check > /dev/null; is "  nor is one that waits told as newer" "$(status newest_seen)" null

device 1; quiet; jq -c '.at += 90000000 | .since += 90000000' /var/lib/crumpet-os/looked > "$work/ahead"
cp "$work/ahead" /var/lib/crumpet-os/looked; echo "2 $(($(date +%s) + 90000000))" > /var/lib/crumpet-os/quiet-tried
quiet; is "a clock that was years ahead does not stop updates" "$(count asked) $(count installs)" "2 2"

device 1; quiet; later 21; server 3
fallocate -l "$(($(stat -fc '%a * %S' /var/lib/crumpet-os)))" /var/lib/crumpet-os/full; cat /dev/zero > /var/lib/crumpet-os/rest 2>/dev/null
echo x 2>/dev/null > /var/lib/crumpet-os/more; is "(the disk is full)" "$(stat -c %s /var/lib/crumpet-os/more 2>/dev/null || echo 0)" 0
quiet; is "with a full disk updates still come" "$(count asked) $(count installs)" "2 2"
quiet; is "  and not every hour" "$(count asked) $(count installs)" "2 2"
mkdir -p "$work/asound/card0/pcm0p/sub0"; echo "state: RUNNING" > "$work/asound/card0/pcm0p/sub0/status"
server 4; rm /run/crumpet-os/quiet-tried; jq -c '.at -= 90000' /run/crumpet-os/looked > "$work/before"; cp "$work/before" /run/crumpet-os/looked
quiet; is "  a film is not disturbed then either" "$(count installs) $(grep -c playing "$work/said")" "2 1"
rm /var/lib/crumpet-os/{full,rest,more}; jq -c '.at -= 90000' /run/crumpet-os/looked > "$work/before"; cp "$work/before" /run/crumpet-os/looked
quiet; is "  with room again it is kept on the disk" "$(ls /run/crumpet-os/looked 2>/dev/null) $(jq -r .version /var/lib/crumpet-os/looked)" " 4"

device 1; touch "$work/silent"; is "a server that says nothing is told as it is" "$(update check 2>&1 | tail -1)" \
  "The update server could not be reached, or its answer was not signed by Crumpet OS."


error() { cat /run/crumpet-os/error; }
device 2; rm "$work"/boot/EFI/Linux/*; start_file 2+0-0; start_file 1; start install
is "installing does not take the version that somebody goes back to" "$? $(count updates) $(error)" "1 0 Another version is waiting for a restart. Restart first."
device 1; start_file 1.1+2-0 CRUMPET_CHANGED=yes; start install
is "  nor changes that wait for a restart" "$? $(count updates)" "1 0"
device 1; start_file 2+2-0; start install; is "  but a newer one may replace one that waits" "$(count updates)" 1
# systemd-sysupdate would take whichever is the smallest.
for other in "ROOT _empty 4 0" "ROOT _empty 9 0" "ROOT someone 9 1" "USR _empty 9 1"; do
  read -r type name size updates <<< "$other"; device 1; echo ",{\"node\":\"/dev/fake4\",\"type\":\"$type\",\"name\":\"$name\",\"size\":$size}" > "$work/other"
  start install; is "beside another system's $type called $name, of $size, $updates updates" "$(count updates) $(grep -c "Another system" /run/crumpet-os/error)" "$updates $((1 - updates))"
done
rm "$work/other"

if [ -n "$loop" ]; then
  # erased NAME: the partition holds that version, and everything is about to be erased.
  erased() { echo "ROOT crumpet-os_$1" > "$work/partition"; start to_tested; echo "$? $(files) $(cat "$work/partition")"; }
  device 4; rm "$work"/boot/EFI/Linux/*; start_file 4+0-0; start_file 1.1 CRUMPET_CHANGED=yes
  is "erasing after going back to changes of an older version" "$(erased 1.1)" "0 4 ROOT _empty"
  device 4; start_file 1.1 CRUMPET_CHANGED=yes; is "  or with them as the version before" "$(erased 1.1)" "0 4 ROOT _empty"
  device 1; start_file 1.1+2-0 CRUMPET_CHANGED=yes; is "  or waiting" "$(erased 1.1)" "0 1 ROOT _empty"
  device 4; start_file 3; is "  a tested version before stays" "$(erased 3)" "0 3 4 ROOT crumpet-os_3"
  device 4; start_file 1.1 CRUMPET_CHANGED=yes; is "  whatever the partition is called" "$(erased 7)" "0 4 ROOT _empty"
  device 4; start_file 1.1 'PRETTY_NAME="Crumpet OS 1 with your changes"'; is "  and changes from before they said so" "$(erased 1.1)" "0 4 ROOT _empty"
  device 1; start_file 1.1 CRUMPET_CHANGED=yes; echo "PARTIAL crumpet-os_2" > "$work/partition"; start to_tested
  is "a partition that is half written is found and mended" "$? $(cat "$work/partition")" "0 ROOT _empty"
else
  echo "(no loop device here, so erasing was not tried)"
  [ -z "${GITHUB_ACTIONS:-}" ] || failed=1
fi

beside 1.1; own 1 htop; mkdir -p /var/lib/crumpet-os/work/up; echo x > /var/lib/crumpet-os/work/up/x
echo "code 1234" > "$work/trust"; start change "remove htop"
is "nothing is made here before its key was confirmed" "$(error | grep -c "type 1234 ") $(ls /var/lib/crumpet-os/work)" "1 up"
echo trusted > "$work/trust"
start change "remove htop"; is "what a power cut left is removed first" "$(ls /var/lib/crumpet-os/work 2>&1 | grep -c "No such")" 1
beside 1.1; own 1 htop; truncate -s 3500M /var/lib/crumpet-os/tested/crumpet-os_1.root; echo x > /var/lib/crumpet-os/tested/crumpet-os_1.efi
stub stat <<< $'#!/bin/bash\ncase $* in *%a*) echo "5 * 1073741824" ;; *) exec /usr/bin/stat "$@" ;; esac'
start install; is "an update with changes looks for room before it comes" "$(count updates) $(error)" "0 There is not enough space. This needs 7 GB free."
truncate -s 3G /var/lib/crumpet-os/tested/crumpet-os_0.root; start install; is "  and counts what goes for it" "$(count updates)" 1
rm "$work/updates" /var/lib/crumpet-os/tested/*.root; start install; is "  and guesses when there is nothing to go by" "$(count updates) $(error)" "0 There is not enough space. This needs 9 GB free."
rm "$work/bin/stat"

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
