#!/bin/bash
# test-updates.sh VERSION1 VERSION2 [TEST...]
# Installs, breaks and cuts off updates in a virtual machine, and checks what the device does.
# VERSION1 and VERSION2 are the paths of two builds of one edition with "test", without the
# ".raw", such as out/crumpet-os-tv_1-test. Every later version is VERSION2 with another number
# put in, so VERSION2 has to be 2 and the others one digit.
# Without TEST, all of them, in the order below: about two and a half hours. Each starts from a fresh disk.
#
# Pulling the plug here loses what the device had not handed to its disk yet. A real disk can
# also lose what it was handed last, and that is not tried.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
one=$(readlink -f "$1.raw") two=$(readlink -f "$2.raw"); two=${two%.raw}; shift 2
[[ $one =~ crumpet-os-([a-z]+)_([0-9.]+)-test ]] && edition=${BASH_REMATCH[1]} v1=${BASH_REMATCH[2]}
[[ $two =~ _([0-9.]+)-test ]] && v2=${BASH_REMATCH[1]}
work=$(mktemp -d /var/tmp/crumpet-test.XXXXXX) srv=$work/srv; mkdir "$srv"
export CRUMPET_VM=$work/vm CRUMPET_MEMORY=${CRUMPET_MEMORY:-2300}
vm() { "$top/tools/vm.py" "$@"; }
python3 -m http.server 8000 --directory "$srv" 2> "$work/http.log" & server=$!
trap 'vm quit 2>/dev/null; kill -CONT $server; kill $server; rm -rf "$work"' EXIT

zstd -q -T0 -1 --long=27 "$two.root.raw" -o "$work/system.zst" # As a release has it.

failed=0
say() { printf '%s  %s\n' "$(date +%T)" "$*"; }
ok() { say "  ok: $1"; }
bad() { say "  FAILED: $1"; failed=1; }
sh() { timeout 60 "$top/tools/vm.py" sh "$1" 2>/dev/null; }
# inside UNIT...: for after a failure, how that start went: how long it runs, what it still waits for, and what these units did.
inside() {
  sh "cut -d' ' -f1 /proc/uptime; cat /proc/sys/kernel/random/boot_id; systemctl list-jobs --no-pager --no-legend; systemd-analyze critical-chain --no-pager $1; journalctl -b --no-pager -o short-monotonic $(printf -- '-u %s ' "$@") | tail -n 40" | sed 's/^/      /'
}
# As the person at the device, not as root.
person() { sh "systemd-run --quiet --user -M crumpet@ --pipe --wait $*"; }
status() { # A busy machine may not answer in time.
  local s _
  for _ in 1 2 3; do s=$(person crumpet-os-update status); jq -e .running <<< "$s" >/dev/null 2>&1 && break; s=; sleep 2; done
  echo "${s:-null}"
}
# is FIELD VALUE: no answer, or one without that field, is not "null".
is() {
  local now; now=$(status | jq -rc "if type == \"object\" and has(\"${1%%.*}\") then .$1 else \"not told\" end")
  [ "$now" = "$2" ] && ok "$1 is $2" || bad "$1 is ${now:-not told}, not $2"
}
# What the edition starts into.
screen=plasmashell; [ "$edition" != tv ] || screen=crumpet-home
start() { sh true; for _ in $(seq 150); do sh "pgrep -x $screen" >/dev/null && return; sleep 2; done; bad "the home screen did not come up"; exit 1; }
fresh() { vm quit 2>/dev/null; sleep 1; vm start "$one" 1280 720; start; }
# Waits until VERSION runs and is no longer on trial.
settled() {
  local end=$((SECONDS + ${2:-1500}))
  while [ $SECONDS -lt $end ]; do
    [ "$(status | jq -r '"\(.running) \(.trial)"' 2>/dev/null)" = "$1 false" ] && { ok "version $1 runs and is kept"; return; }
    sleep 5
  done
  bad "version $1 did not come to run: $(status)"
  exit 1 # Everything after it would wait as long, and say nothing new.
}
# put WHAT IN_ITS_PLACE FILE: changes text of the same length inside a system.
put() {
  local at; at=$(LC_ALL=C grep -aobFm1 "$1" "$3" | head -1 | cut -d: -f1)
  [[ $at =~ ^[0-9]+$ ]] && [ ${#1} = ${#2} ] || { bad "$1 could not be changed in version ${3##*_}"; return; }
  printf %s "$2" | dd of="$3" conv=notrunc bs=1 seek="$at" status=none
}
# publish VERSION [more kernel command line] [garbage]
# With $day, such as 2026/01/31, the version says it was made of Arch's packages of that day.
publish() {
  local name=$srv/crumpet-os-${edition}_$1 parts=$work/parts s built
  rm -rf "$srv"/* "$parts"; mkdir "$parts"
  if [ "${3:-}" = garbage ]; then head -c 300M /dev/urandom > "$name.root.raw"
  elif [ "$1" = "$v2" ]; then ln "$work/system.zst" "$name.root.raw.zst"
  else
    # The system says which version it is too.
    cp --reflink=auto "$two.root.raw" "$work/system"
    put "IMAGE_VERSION=\"$v2\"" "IMAGE_VERSION=\"$1\"" "$work/system"
    built=$(sed -n 's/^Snapshot=//p' "$top/mkosi.conf")
    [ -z "${day:-}" ] || put "$built" "$day" "$work/system"
    zstd -q -T0 -1 --long=27 "$work/system" -o "$name.root.raw.zst"; rm "$work/system"
  fi
  if [ "$1" = "$v2" ]; then cp "$two.efi" "$name.efi"; else
    for s in linux initrd cmdline osrel uname; do
      objcopy --dump-section ".$s=$parts/$s" "$two.efi" "$parts/copy" 2>/dev/null
    done
    tr -d '\0' < "$parts/osrel" | sed "s/^IMAGE_VERSION=.*/IMAGE_VERSION=$1/" > "$parts/osrel.new"
    ukify build --linux="$parts/linux" --initrd="$parts/initrd" --os-release=@"$parts/osrel.new" \
      --cmdline="$(tr -d '\0' < "$parts/cmdline" | sed "s/crumpet-os_$v2/crumpet-os_$1/") ${2:-}" \
      --uname="$(tr -d '\0' < "$parts/uname")" --output="$name.efi" > /dev/null 2>&1
  fi
  # Not for devices, but listed.
  for kind in install disk; do echo "for people" | xz > "$srv/$kind-crumpet-os-${edition}_$1.raw.xz"; done
  "$top/tools/release.sh" sign "$srv" 2>/dev/null
}
# Prints whether it went well: "success", or anything else. It takes longer than sh() waits, so it is
# left running and asked about. Asked of this command and not of the service, which keeps the result of
# the time before until it starts.
install() {
  local now
  sh "systemd-run --quiet --user -M crumpet@ --unit=ask crumpet-os-update install && touch /run/asked"
  while sleep 3; now=$(sh "systemctl --user -M crumpet@ is-active ask"); [[ $now != @(inactive|failed) ]]; do :; done
  [ "$now" = failed ] || now=$(sh "test -e /run/asked && echo success")
  sh "rm -f /run/asked; systemctl --user -M crumpet@ reset-failed ask"
  echo "${now:-not started}"
}
# change WHAT...: as the person, one of the commands that change the system. Prints what it said.
change() {
  sh "systemd-run --quiet --user -M crumpet@ --unit=change -p StandardOutput=truncate:/home/crumpet/said crumpet-os-update $*"
  while sleep 3; [[ $(sh "systemctl --user -M crumpet@ is-active change") != @(inactive|failed) ]]; do :; done
  sh "tail -n 1 /home/crumpet/said; systemctl --user -M crumpet@ reset-failed change"
}
# The number is put back, as each try takes one, and the tests name the version that comes.
retried() { # change, and again when the downloads were lost, as it tells a person to. Arch's archive can be away for minutes.
  local said count try; count=$(sh "cat /var/lib/crumpet-os/own-number || echo 0")
  for try in 1 2 3 4; do
    said=$(change "$@"); [[ $said == *"could not be downloaded"* && $try != 4 && $count =~ ^[0-9]+$ ]] || break
    say "  $*: $said Waiting for $((try * 2)) minutes." >&2
    sleep $((try * 120)); sh "echo $count > /var/lib/crumpet-os/own-number"
  done
  [ $try = 1 ] || echo "::warning::$*: $try tries, as downloads were lost" >&2
  echo "$said"
}
changed() { local said; said=$(retried "${@:2}"); [[ $said == 100% ]] && ok "${*:2}" || bad "${*:2}: $said"; is waiting "$1"; }
refuses() { local said; said=$(change "${@:2}"); [[ $said == *"$1"* ]] && ok "refused ${*:2}: $said" || bad "${*:2}: $said"; is waiting null; }
has() { sh "command -v $1" >/dev/null && ok "$1 is there" || bad "$1 is missing"; }
has_not() { [ "$(sh "command -v $1 || echo none")" = none ] && ok "$1 is not there" || bad "$1 is still there"; }
# reaches PERCENT: starts an update, and waits until it is that far and still being made.
reaches() {
  local now
  sh "rm -f /run/crumpet-os/progress; systemctl start --no-block crumpet-os-install"
  for _ in $(seq 600); do
    now=$(sh "systemctl show -P ActiveState crumpet-os-install; cat /run/crumpet-os/progress" | paste -sd' ')
    [[ $now =~ ^activating\ ([0-9]+)$ ]] && [ "${BASH_REMATCH[1]}" -ge "$1" ] && { ok "an update is at ${BASH_REMATCH[1]}%"; return; }
    [[ $now == @(inactive|failed)\ [0-9]* ]] && break
    sleep 0.2
  done
  bad "no update was caught at $1%: $now"
}
boot() { sh "cat /proc/sys/kernel/random/boot_id"; }
# unplug [COMMAND]: pulls the plug from inside, after COMMAND. Nobody is left there to say that it worked.
unplug() { timeout "${2:-10}" "$top/tools/vm.py" sh "${1:-:}; echo b > /proc/sysrq-trigger" 2>/dev/null; }
restarted() { # BOOT TRIES: waits until the device runs, and not as BOOT any more.
  for _ in $(seq "$2"); do
    # What is asked while nothing runs is lost. Waiting for its answer would take longer than the start.
    [ -n "$1" ] || break # Any start would do then, also the one before.
    sleep 2; [[ $(timeout 5 "$top/tools/vm.py" sh "cat /proc/sys/kernel/random/boot_id" 2>/dev/null) =~ ^[0-9a-f-]{36}$ && ${BASH_REMATCH[0]} != "$1" ]] && return
  done
  bad "it did not restart${1:+ in time}"; exit 1 # What comes after it could pass without that.
}
# Nobody is left to answer here either. sh() would wait for that until long after the next start.
restart() { local before; before=$(boot); timeout 10 "$top/tools/vm.py" sh "systemctl reboot" 2>/dev/null; restarted "$before" 200; }
installed() { [ "$(install)" = success ] && ok "version $1 installed" || bad "version $1 did not install"; is waiting "$1"; }

t_update() {
  fresh; publish "$v2"
  sh "echo kept > /home/crumpet/file"
  person crumpet-os-update check | jq -e ".available == \"$v2\"" >/dev/null && ok "offered" || bad "not offered"
  installed "$v2"
  sh "journalctl -b --no-pager -o cat _SYSTEMD_USER_UNIT=ask.service" | grep -q '^100%$' && ok "progress shown" || bad "no progress"
  restart; settled "$v2"
  is previous "$v1"
  [ "$(sh "cat /home/crumpet/file")" = kept ] && ok "files kept" || bad "files lost"
  person crumpet-os-update rollback; is waiting "$v1"; restart; settled "$v1"
  is went_back_from "$v2"; is left_changed false; is failed null
  person crumpet-os-update check | jq -e ".available == null" >/dev/null && ok "not offered again" || bad "offered again"
  say "  the version that was left gets another try"
  person crumpet-os-update again; is waiting "$v2"; is went_back_from null; restart; settled "$v2"
  person crumpet-os-update rollback; is waiting "$v1"
  person crumpet-os-update again; is waiting null; is went_back_from null; restart; settled "$v2"
  person crumpet-os-update again 2>/dev/null && bad "nothing to try again, but no error" || ok "nothing left to try again"
  publish 3; installed 3; restart; settled 3
}
menu() { grep -aq "Reboot Into Firmware" "$work/vm/serial.log"; }
t_menu() { # Nobody can change how the system starts from the start menu, and so become root.
  fresh; sh "bootctl set-timeout-oneshot menu-force && systemctl reboot"
  for _ in $(seq 60); do menu && break; sleep 1; done
  menu && ok "the start menu is there" || bad "no start menu"
  # In the editor this goes in front of the kernel's command line. The menu itself does
  # nothing with a z, unlike with a number.
  vm key e z z z spc; sleep 2; vm key ret; sleep 5; start
  sh "cat /proc/cmdline" | grep -q root= && ok "it started" || bad "it did not start"
  sh "cat /proc/cmdline" | grep -q zzz && bad "the start menu can be edited" || ok "the start menu cannot be edited"
}
started_from() { sh "tail -c +5 /sys/firmware/efi/efivars/LoaderImageIdentifier-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f | tr -d '\\0'"; }
switches() { sh "systemd-run --quiet --user -M crumpet@ --pipe --wait crumpet-os-switch to 0A0B 2>&1 && echo done"; }
not_chosen() { # BOOT: one question, so that no answer is not taken for a no.
  local list; list=$(sh "cat /proc/sys/kernel/random/boot_id; ls /sys/firmware/efi/efivars")
  [[ $list == "$1"*Boot0A0B-* && $list != *BootNext-* ]] && ok "nothing is chosen for the next start" || bad "something is chosen all the same: $list"
}
t_switch() { # Another system is found in the firmware's list, and starts once. A second copy of the start menu stands in for Windows.
  local windows='\EFI\Microsoft\Boot\bootmgfw.efi' usual file before said
  fresh; usual=$(started_from)
  file=${usual//\\//} # The image has a start menu for 32 bits beside it.
  [ -n "$usual" ] && [ "$usual" != "$windows" ] && ok "it started from $usual" || bad "it is not known what it started from: $usual"
  [ "$(person crumpet-os-switch list)" = "[]" ] && ok "there is no other system" || bad "found: $(person crumpet-os-switch list)"
  # The firmware's entry, as Windows makes it.
  sh "boot=\$(bootctl -x) && mkdir -p \$boot/EFI/Microsoft/Boot && cp \$boot$file \$boot/EFI/Microsoft/Boot/bootmgfw.efi && sync && python3 - <<'P'
import struct, uuid
v = '/sys/firmware/efi/efivars/%s-%s'
part = open(v % ('LoaderDevicePartUUID', '4a67b082-0a4c-41cf-b6c7-440b29bb8c4f'), 'rb').read()[4:].decode('utf-16-le').strip('\\0').lower()
node = lambda kind, sub, data: struct.pack('<BBH', kind, sub, 4 + len(data)) + data
wide = lambda text: text.encode('utf-16-le') + bytes(2)
at = '/sys/class/block/' + __import__('os').path.basename(__import__('os').path.realpath('/dev/disk/by-partuuid/' + part))
number, start, size = (int(open(at + '/' + name).read()) for name in ('partition', 'start', 'size'))
path = node(4, 1, struct.pack('<IQQ', number, start, size) + uuid.UUID(part).bytes_le + bytes([2, 2])) + node(4, 4, wide('\\\\EFI\\\\Microsoft\\\\Boot\\\\bootmgfw.efi')) + node(127, 255, b'')
open(v % ('Boot0A0B', '8be4df61-93ca-11d2-aa0d-00e098032b8c'), 'wb', buffering=0).write(struct.pack('<IIH', 7, 1, len(path)) + wide('Windows Boot Manager') + path)
P"
  said=$(person crumpet-os-switch list)
  [ "$(jq -r '.[] | .id + .name' <<< "$said")" = 0A0BWindows ] && ok "Windows is found" || bad "Windows is not found: $said"
  before=$(boot); person crumpet-os-switch to 0A0B; restarted "$before" 200; start
  [ "$(started_from)" = "$windows" ] && ok "the firmware started Windows" || bad "it started from $(started_from)"
  restart; start
  [ "$(started_from)" = "$usual" ] && ok "the start after it is as usual" || bad "the start after it came from $(started_from)"
  # It was deleted, and the firmware still lists it.
  sh "rm \$(bootctl -x)/EFI/Microsoft/Boot/bootmgfw.efi && sync"; before=$(boot)
  said=$(switches); [[ $said == *"not there any more"* ]] && ok "refused: $said" || bad "a deleted system was not refused: $said"
  not_chosen "$before"
  # When the restart is refused, a later one must not lead there. systemd-inhibit refuses it to everyone but root.
  sh "cp \$(bootctl -x)$file \$(bootctl -x)/EFI/Microsoft/Boot/bootmgfw.efi; systemd-run --quiet --unit=holds systemd-inhibit --what=shutdown --mode=block sleep 300; until systemd-inhibit --list | grep -q sleep; do sleep 1; done"
  said=$(switches); [ "$said" != done ] && ok "the restart is refused: $said" || bad "the restart was not refused"
  # In this start it was chosen only now, as the deleted one never was.
  [ "$(sh "journalctl -b -q -o cat -u crumpet-os-other@0A0B.service | grep -c ^Finished")" = 1 ] && ok "it had been chosen" || bad "it was never chosen, so nothing was taken back"
  not_chosen "$before"
}
t_key() {
  # The key that signs is replaced, and the device has never heard of the new one.
  fresh; publish "$v2"
  local main=$work/main.asc home=$work/moved
  GNUPGHOME=$top/test-key gpg --batch --armor --export-secret-keys > "$main"
  "$top/tools/release.sh" new-signing-key "$main" "$work/new" > /dev/null
  mkdir -m 700 "$home"; GNUPGHOME=$home gpg --batch -q --import "$work/new/github-secret.asc" 2>/dev/null
  "$top/tools/release.sh" sign "$srv" "$home" 2>/dev/null
  installed "$v2"
}
refused() { # FILE WHAT: the update fails, and not because it never asked the server for that file.
  local before after result; before=$(grep -cF "GET /$1 " "$work/http.log"); result=$(install)
  after=$(grep -cF "GET /$1 " "$work/http.log")
  [ "$result" = failed ] && [ "$after" -gt "$before" ] && ok "refused $2" || bad "$2: $result, asked for $((after - before)) times"
}
t_signature() {
  fresh; publish "$v2"
  local system=crumpet-os-${edition}_$v2.root.raw.zst
  mkdir -m 700 "$work/other"; GNUPGHOME=$work/other gpg --batch -q --passphrase '' --quick-gen-key other ed25519 sign never 2>/dev/null
  "$top/tools/release.sh" sign "$srv" "$work/other" 2>/dev/null; refused SHA256SUMS.gpg "another key"
  rm "$srv/SHA256SUMS.gpg"; refused SHA256SUMS.gpg "no signature"
  "$top/tools/release.sh" sign "$srv" 2>/dev/null
  printf '%064d *more\n' 0 >> "$srv/SHA256SUMS"; refused SHA256SUMS.gpg "a changed list"
  "$top/tools/release.sh" sign "$srv" 2>/dev/null
  cp --remove-destination "$work/system.zst" "$srv/$system" # Not the shared one.
  printf changed | dd of="$srv/$system" conv=notrunc bs=1 seek=900000000 status=none; refused "$system" "a changed system"
  is waiting null; restart; start; settled "$v1"
  publish "$v2"; installed "$v2" # Nothing else was wrong.
}
broken() { # VERSION WHAT [command line] [garbage]
  say "  $2"; publish "$1" "${3:-}" "${4:-}"; installed "$1"; restart; settled "$v1"; is failed "$1"; is waiting null
}
dropin() { printf 'systemd.set_credential_binary=systemd.unit-dropin.%s:%s' "$1" "$(printf "$2" | base64 -w0)"; }
t_broken() {
  fresh
  broken 3 "the system partition is garbage" "" garbage
  broken 4 "the kernel panics" init=/usr/bin/true
  broken 5 "the home screen never comes" systemd.mask=sddm.service
  broken 6 "the start gets stuck" "$(dropin sddm.service '[Service]\nExecStartPre=/usr/bin/sleep infinity\nTimeoutStartSec=infinity\n')"
  broken 7 "the system freezes while starting" "$(dropin NetworkManager.service '[Service]\nExecStartPre=/bin/sh -c "echo 1 > /sys/fs/cgroup/init.scope/cgroup.freeze"\n')"
}
t_next() { # What is offered after a version that failed.
  fresh; broken 5 "a version fails" "" garbage
  publish 4; [ "$(install)" = failed ] && sh "cat /run/crumpet-os/error" | grep -q "no newer version" && ok "nothing newer, and says so" || bad "went below a version that failed"
  publish 6; installed 6; restart; settled 6
}
t_freeze() {
  fresh; sh "echo 1 > /sys/fs/cgroup/init.scope/cgroup.freeze" & sleep 75
  start; settled "$v1"
  [ "$(sh "cut -d. -f1 /proc/uptime")" -lt 75 ] && ok "a frozen system restarted by itself" || bad "still frozen"
}
# pull_at WHERE: starts an update and pulls the plug there. "50" is while the system is at 50%, "file 50"
# when half of the start file is written, and "end" right after it is done. The device does it by
# itself, as nothing outside is quick enough: this "b" restarts at once and saves nothing. Just before,
# it tells the serial port, which is a file here, whether it was in time.
pull_at() {
  local before size=0; before=$(boot)
  [[ $1 != file* ]] || size=$(($(stat -c %s "$two.efi") * ${1#file } / 100))
  cat > "$work/cut" <<S
new() { stat -c %s /boot/EFI/Linux/.[!.]* 2>/dev/null | sort -n | tail -1; }
now() { cat /run/crumpet-os/progress 2>/dev/null; }
# "stty" waits until that is really written. Without it, the restart is sometimes faster.
pull() { echo "plug pulled at $1: \$1" > /dev/ttyS0; stty -F /dev/ttyS0 cs8; echo b > /proc/sysrq-trigger; }
rm -f /run/crumpet-os/progress
[ "$1" != end ] || { systemctl start crumpet-os-install && pull "in time"; pull "of no use, as it was not installed"; }
systemctl start --no-block crumpet-os-install
while :; do
  case "$1" in
    file*) s=\$(new); [ "\${s:-0}" -le $size ] || pull "in time" ;;
    *) p=\$(now); [ "\${p:--1}" -lt "$1" ] || { [ "\$p" -lt 85 ] && pull "in time"; } ;;
  esac
  [ "\$(now)" != 100 ] || pull "too late"
done
S
  sh "echo $(base64 -w0 "$work/cut") | base64 -d > /run/cut; systemd-run --quiet --collect bash /run/cut"
  restarted "$before" 300; start
  say "  plug pulled at $1: $(status)"
  grep -aq "plug pulled at $1: in time" "$work/vm/serial.log" && ok "that was in time" || bad "the plug was not pulled then"
  local now; now=$(sh "systemctl show -P Result systemd-repart"); [ "$now" = success ] || bad "systemd-repart: ${now:-no answer}"
}
t_power() {
  fresh; publish "$v2"
  local at
  for at in 0 20 60 80 "file 0" "file 30" "file 60" "file 90"; do
    pull_at "$at"; settled "$v1"; is waiting null
  done
  pull_at end # What is said to be done has to be on the disk.
  settled "$v2"
  # While a new version starts for the first time. That is one of its two tries.
  publish 3; installed 3; restart
  local now all= # Not as the person, who may not be signed in yet.
  for _ in $(seq 100); do now=$(sh "crumpet-os-update status 2>&1"); all+="$(date +%T) ${now:-no answer}"$'\n'; [ "$(jq -c '[.running, .trial]' <<< "$now" 2>/dev/null)" = '["3",true]' ] && break; sleep 0.5; done
  if [ "$(jq -c '[.running, .trial]' <<< "$now" 2>/dev/null)" = '["3",true]' ]; then ok "it is on trial"
  else bad "it is not on trial"; uniq -s 8 <<< "$all" | cut -c 1-200; inside crumpet-os-healthy crumpet-os-status sddm; fi
  vm quit; sleep 1; vm again 1280 720; settled 3
}
t_name() { # The plug is pulled just as the start file gets its final name, which can leave it empty.
  fresh; publish "$v2"
  local before; before=$(boot) # And from inside, as in pull_at().
  sh "systemd-run --quiet --collect bash -c 'until [ -e /boot/EFI/Linux/crumpet-os_$v2+2-0.efi ]; do :; done; echo b > /proc/sysrq-trigger'"
  sh "systemctl start --no-block crumpet-os-install"
  restarted "$before" 150; start; say "  after the cut: $(status)"
  [ "$(status | jq -r .running)" = "$v2" ] || { is waiting null; installed "$v2"; restart; }
  settled "$v2"
}
t_network() {
  fresh; publish "$v2"
  reaches 5; kill -STOP $server; sleep 200
  say "  server silent for 200 s: $(status)"
  kill -CONT $server; while sleep 3; [ "$(status | jq -r .busy 2>/dev/null)" = true ]; do :; done
  say "  $(sh "systemctl show -P Result crumpet-os-install")"
  is running "$v1"; is waiting null; installed "$v2"
}
t_full() {
  fresh; publish "$v2"; sleep 5
  [ "$(sh "ls /var/lib/crumpet-os/room | wc -l")" = 4 ] && ok "room set aside" || bad "no room set aside"
  fill; back "after filling it"
  fill; restart; start; back "after filling it again and restarting"
  installed "$v2"; fill; restart; settled "$v2"
}
fill() {
  sh "for s in 1G 100M 10M 1M 100K 4K; do i=\$(date +%s); while fallocate -l \$s /home/crumpet/big\$s.\$i 2>/dev/null; do i=\$((i + 1)); done; done; sync"
  say "  $(sh "df -h /var | tail -1")"
}
back() { # The home screen came up, stays up, and can be used.
  local first _
  for _ in $(seq 12); do
    first=$(sh "pgrep -x $screen"); sleep 20
    [ -n "$first" ] && [ "$(sh "pgrep -x $screen")" = "$first" ] && [ "$(status)" != null ] && { ok "the home screen works $1"; return; }
  done
  bad "no home screen $1"
}
t_own() { # Packages that the person adds. They come from Arch's archive.
  fresh
  local key; key=$(sh "sha256sum < /usr/lib/systemd/import-pubring.pgp")
  refuses "no package called" add no-such-package-at-all
  refuses "not the name of a package" add ../htop
  changed "$v1.2" add htop sl; restart; settled "$v1.2"; has htop; has sl
  sh "cat /usr/lib/os-release" | grep -qx "CRUMPET_BASE=$v1" && ok "says what it was made from" || bad "does not say what it was made from"
  [ "$(status | jq -c .packages)" = '["htop","sl"]' ] && ok "says what was added" || bad "says $(status)"
  refuses "Only packages that were added" remove bash
  say "  the plug is pulled while a version is being made"
  sh "rm /run/crumpet-os/progress; systemctl start --no-block 'crumpet-os-change@remove\\x20sl.service'"
  local _ now
  for _ in $(seq 600); do now=$(sh "cat /run/crumpet-os/progress"); [[ $now =~ ^[0-9]+$ && $now -ge 33 ]] && break; sleep 0.5; done
  [[ $now =~ ^[0-9]+$ && $now -ge 33 && $now -lt 100 ]] && ok "it is being made" || bad "it is not being made"
  vm quit; sleep 1; vm again 1280 720; start
  settled "$v1.2"; is waiting null
  changed "$v1.4" remove sl; restart; settled "$v1.4"; has htop; has_not sl
  publish "$v2"
  say "  a new tested version that what was added does not fit"
  sh "echo no-such-package-at-all > /run/packages; mount --bind /run/packages /usr/lib/crumpet-os/own/packages"
  is held_back null; [ "$(install)" = failed ] && ok "not installed" || bad "installed it anyway"
  is held_back.version "$v2"; say "  $(status | jq -r .held_back.why)"; is waiting null
  sh "umount /usr/lib/crumpet-os/own/packages"
  say "  a new tested version keeps what was added"
  installed "$v2.6"; restart; settled "$v2.6"; has htop; is tested "$v2"
  [ "$(sh "sha256sum < /usr/lib/systemd/import-pubring.pgp")" = "$key" ] && ok "takes updates from the same key" || bad "the key changed"
  person crumpet-os-update rollback; restart; settled "$v1.4"; has htop; is tested "$v1"
  is left_changed true; sh "systemctl start crumpet-os-again || echo no" | grep -q no && ok "changes wait for whoever left them" || bad "changes came back"
  is waiting null
  changed "$v1.7" tested; restart; settled "$v1.7"; has_not htop
  publish 3; installed 3; restart; settled 3
}
# Until nothing more is drawn for a moment, but not for ever.
drawn() {
  local size=
  for _ in 1 2 3 4 5; do [ "$size" != "$(stat -c %s "$1")" ] || return 0; size=$(stat -c %s "$1"); sleep 1; done
}
# says TEXT [counting]: waits until the firmware's screen has it. One that counts down never stops drawing.
# It writes the same to the serial port. Only what came after the last one counts.
says() {
  local log=$work/vm/serial.log at
  for _ in $(seq 120); do
    at=$(tail -c +"$((read_to + 1))" "$log" 2>/dev/null | LC_ALL=C grep -abom1 "$1" | head -1 | cut -d: -f1)
    [ -z "$at" ] || { read_to=$((read_to + at + ${#1})); [ "${2:-}" = counting ] || drawn "$log"; return; }
    sleep 1
  done
  bad "the firmware's screen never said: $1"; exit 1
}
t_secure() { # Secure Boot is on, and the firmware knows only Microsoft's keys. Ours are confirmed as a person does it.
  local said code read_to=0
  vm quit 2>/dev/null; sleep 1; CRUMPET_SECURE_BOOT=all vm start "$one" 1280 720
  says "Security Violation"; ok "nothing of ours starts before the key is confirmed"
  vm key ret; says "Press any key" counting; vm key ret; says "Enroll key from disk"; vm key down ret
  says "Select Key"; vm key ret; says "crumpet-os.cer"; vm key down down ret
  says "View key"; vm key down ret; says "Enroll the key"; vm key down ret; says "Reboot"; vm key ret
  start; settled "$v1"
  [ "$(sh "mokutil --sb-state")" = "SecureBoot enabled" ] && ok "Secure Boot is on" || bad "Secure Boot: $(sh "mokutil --sb-state 2>&1")"
  [ "$(sh "/usr/lib/crumpet-os/secure-start ask")" = trusted ] && ok "our key is trusted" || bad "our key is not trusted"
  publish "$v2"; installed "$v2"; restart; settled "$v2"
  say "  a version that nobody signed"
  publish 3; installed 3; restart; settled "$v2"; is failed 3; is waiting null
  say "  a version that is made here"
  said=$(change add sl); code=$(grep -oE 'type [0-9]{4} ' <<< "$said" | tr -dc 0-9)
  [ -n "$code" ] && ok "refused: $said" || { bad "add sl: $said"; exit 1; }
  is waiting null
  read_to=$(stat -c %s "$work/vm/serial.log"); timeout 10 "$top/tools/vm.py" sh "systemctl reboot" 2>/dev/null
  says "Press any key" counting; vm key ret; says "Enroll MOK"; vm key down ret; says "View key"; vm key down ret
  says "Enroll the key"; vm key down ret; says "Password"; vm key $(grep -o . <<< "$code") ret; says "Reboot"; vm key ret
  start; settled "$v2"
  changed "$v2.1" add sl; restart; settled "$v2.1"; has sl
}
t_held() { # A new tested version that added packages do not fit.
  # On that day Arch did not have btdu yet, and pipewire-alsa goes only with the pipewire of then.
  local older=2026/11/20 gone=btdu pinned=pipewire-alsa said
  fresh; changed "$v1.1" add htop $pinned $gone; restart; settled "$v1.1"; has htop; is held_back null
  day=$older publish 3
  mv "$srv/SHA256SUMS.gpg" "$work/kept.gpg"; said=$(change install); is held_back null; say "  $said"
  mv "$work/kept.gpg" "$srv/SHA256SUMS.gpg"
  held 3
  restart; settled "$v1.1"; is held_back.version 3
  refuses "Only packages that were added" install without bash; is held_back.version 3
  changed 3.3 install without $gone $pinned; is held_back null
  restart; settled 3.3; has htop; is held_back null; is tested 3
  [ "$(status | jq -c .packages)" = '["htop"]' ] && ok "kept the others" || bad "says $(status)"
  person crumpet-os-update rollback; restart; settled "$v1.1"
  day=$older publish 4; held 4
  changed 4 install tested; is held_back null
  restart; settled 4; has_not htop; is held_back null; is previous "$v1.1"
  [ "$(status | jq -c '[.tested, .packages, .newest]')" = '["4",[],false]' ] && ok "the tested version as it is" || bad "says $(status)"
  person crumpet-os-update rollback; restart; settled "$v1.1"
  # What it was made from is still there.
  changed "$v1.5" remove $gone; restart; settled "$v1.5"; has htop
}
held() { # VERSION: it is not installed, and says which packages are at fault.
  refuses "Arch has no package called: $gone." install
  [ "$(status | jq -c '.held_back | [.version, (.packages | sort)]')" = "[\"$1\",$(jq -nc '$ARGS.positional | sort' --args $gone $pinned)]" ] &&
    ok "says what is at fault" || bad "says $(status)"
}
t_newest() { # What Arch has today, which nobody here tested. So a release does not wait for this one.
  fresh
  local key; key=$(sh "sha256sum < /usr/lib/systemd/import-pubring.pgp")
  say "  $(sh "uname -r")"
  changed "$v1.1" newest; restart; settled "$v1.1"; is newest true
  say "  $(sh "uname -r")"
  [ "$(sh "sha256sum < /usr/lib/systemd/import-pubring.pgp")" = "$key" ] && ok "takes updates from the same key" || bad "the key changed"
  changed "$v1" tested; restart; settled "$v1"; is newest false
}
erase() { # It takes longer than sh() waits.
  local key; key=$(sh "cryptsetup luksUUID /dev/disk/by-partlabel/crumpet-data")
  local before; before=$(sh "cat /proc/sys/kernel/random/boot_id")
  sh "systemd-run --quiet --user -M crumpet@ --collect ${1:-} crumpet-os-reset --erase-everything"
  for _ in $(seq 200); do
    sleep 3; [[ $(sh "cat /proc/sys/kernel/random/boot_id") =~ ^[0-9a-f-]{36}$ && ${BASH_REMATCH[0]} != "$before" ]] && break
  done
  sleep 60; start
  [ "$(sh "test -e /home/crumpet/file || echo gone")" = gone ] && ok "files erased" || bad "files still there"
  sh "touch /home/crumpet/new && ls /home/crumpet/new" | grep -q new && ok "a new home folder" || bad "no home folder"
  # The machine's disk keeps what it is told to forget, like a hard disk. Beside the key is this number.
  # That "forget" does it, and not only the new key in the same place, is for tools/test-data.sh.
  [[ $key =~ ^[0-9a-f-]{36}$ ]] && ! LC_ALL=C grep -aqF "$key" "$work/vm/disk.raw" && ok "the key is gone from the disk" || bad "the key is still on the disk: $key"
  # The top of a subvolume always has this number.
  [ "$(sh "stat -c '%i %U' /var/home /var/home/crumpet | xargs")" = "256 root 256 crumpet" ] && ok "home is a subvolume" || bad "home is an ordinary folder"
}
settings() { # Whether what t_settings set is there.
  local now try
  # nmcli now and then shows the password as empty while another program asks for it too.
  for try in 1 2 3 4 5; do
    now=$(sh "date -d @0 +%z; cat /proc/sys/kernel/hostname; localectl | sed -n 's/.*LANG=//p'; nmcli -s -g 802-11-wireless-security.psk connection show kept 2>/dev/null" | paste -sd' ')
    [ "$now" != "$1" ] || { ok "settings $2"; return; }
    sleep 2
  done
  bad "settings $2: $now"
}
t_settings() { # What a person sets for the device outlives an update and going back.
  fresh; publish "$v2"
  settings "+0000 crumpet C.UTF-8" "as they come"
  person timedatectl set-timezone America/Toronto; person hostnamectl set-hostname living-room
  person localectl set-locale LANG=fr_CA.UTF-8
  person nmcli connection add type wifi con-name kept ifname wlan0 ssid kept wifi-sec.key-mgmt wpa-psk wifi-sec.psk not-a-secret > /dev/null
  local all="-0500 living-room fr_CA.UTF-8 not-a-secret"
  settings "$all" "changed"
  installed "$v2"; restart; settled "$v2"; settings "$all" "kept by an update"
  person crumpet-os-update rollback; restart; settled "$v1"; settings "$all" "kept when going back"
  erase
  settings "+0000 crumpet C.UTF-8" "gone after erasing everything"
}
quiet() { # What crumpet-os-quiet.timer does every hour. The timer itself is off in a test build.
  sh "systemctl start --no-block crumpet-os-quiet"
  while sleep 3; [[ $(sh "systemctl show -P ActiveState crumpet-os-quiet") != @(inactive|failed) ]]; do :; done
  say "  $(sh "journalctl -b -o cat -n 1 _SYSTEMD_UNIT=crumpet-os-quiet.service")"
}
own_tells() { # Crumpet's own home screen for the TV says it by itself, so nothing else may.
  # An older version that runs again is no longer on trial from its first second, so the home screen may still be coming.
  start
  local _ ended
  [ "$(sh "systemctl --user -M crumpet@ is-active crumpet-home.target")" = active ] || { bad "Crumpet's own home screen is not there to say it"; return; }
  # What would show the window has run, and did not stay to show it.
  for _ in $(seq 20); do
    ended=$(sh "systemctl --user -M crumpet@ show -P ExecMainExitTimestampMonotonic crumpet-os-tell")
    [[ $ended =~ ^[1-9] ]] && { ok "nothing covers the home screen, which says it"; return; }
    sleep 3
  done
  bad "a window says it as well, or nothing has looked: $(sh "systemctl --user -M crumpet@ show -P ActiveState crumpet-os-tell")"
}
tells() { # A window on Bigscreen, a notification elsewhere. It stays until someone answers.
  local _ what=notify-send; [ "$edition" != tv ] || what="qml .*tell.qml"
  for _ in $(seq 20); do sh "pgrep -u crumpet -f '$what'" >/dev/null && { ok "it is said on the screen"; return; }; sleep 3; done
  bad "nothing says so: $(sh "journalctl -b -o cat -n 5 _SYSTEMD_USER_UNIT=crumpet-os-tell.service")"
}
t_quiet() { # An update comes by itself, and what the system did by itself is said once.
  fresh; is news null; is automatic install
  publish "$v2"; person crumpet-os-update automatic off; quiet; is waiting null; is looked null
  person crumpet-os-update automatic install; quiet; is waiting "$v2"
  restart; settled "$v2"; is news null
  person crumpet-os-update rollback; is news null; restart; settled "$v1"
  is news.kind went_back; if [ "$edition" = tv ]; then own_tells; else tells; fi
  quiet; is waiting null
  person crumpet-os-update seen "went_back-$v2"; is news null
  publish 3 "" garbage; quiet; is waiting null # It has asked already today.
  sh "rm /var/lib/crumpet-os/looked"; quiet; is waiting 3
  # On a TV also with Bigscreen, which somebody can have chosen.
  if [ "$edition" = tv ]; then person crumpet-home-switch --only-set bigscreen; screen=plasmashell; fi
  restart; settled "$v1"
  is news.kind failed; is news.version 3; tells
  [ "$edition" != tv ] || screen=crumpet-home
}
t_reset() {
  fresh; publish "$v2"
  sh "echo mine > /home/crumpet/file"
  reaches 5 # Erasing cuts it off.
  erase; settled "$v1"; is waiting null; installed "$v2"; restart; settled "$v2"
}
tested_only() { # Nothing is left of what was added, and updates still come.
  settled "$v1"; has_not htop; has_not sl; is packages "[]"; is waiting null; is previous null; is went_back_from null
}
t_erase() { # Erasing also takes away what was added to the system.
  fresh; publish "$v2"
  sh "echo mine > /home/crumpet/file"
  changed "$v1.1" add htop; restart; settled "$v1.1"; has htop
  say "  with the tested version still installed"
  erase; tested_only
  sh "echo mine > /home/crumpet/file"
  changed "$v1.1" add htop; restart; settled "$v1.1"; changed "$v1.2" add sl; restart; settled "$v1.2"; has sl
  say "  with the tested version only kept as a file"
  erase
  # As it was named at this start. Without that, it would be the second try already.
  sh "tail -c +5 /sys/firmware/efi/efivars/LoaderBootCountPath-* | tr -d '\\0'" | grep -qF "+1-1.efi" && ok "erasing used up no try" || bad "erasing used up a try"
  tested_only
  say "  with a version with changes waiting for a restart"
  sh "echo mine > /home/crumpet/file"
  changed "$v1.1" add htop; erase; tested_only
  say "  after going back from a version with changes"
  sh "echo mine > /home/crumpet/file"
  changed "$v1.1" add htop; restart; settled "$v1.1"; changed "$v1" tested; restart; settled "$v1"; is went_back_from "$v1.1"
  erase; tested_only
  installed "$v2"; restart; settled "$v2"
}

protect() { # LINES WHAT...: LINES is what is typed, with \n between two.
  sh "printf '$1\\n' | systemd-run --quiet --user -M crumpet@ --pipe --wait crumpet-os-protect ${*:2} 2>&1"
  true # Only what it says is looked at.
}
right() { [ "$(sh "printf '$1\n' | systemd-run --quiet --user -M crumpet@ --pipe --wait crumpet-os-protect $2 check 2>&1 && echo right")" = right ]; } # PIN PLACE
chosen() { local now; now=$(protect "" status); [ "$now" = "{\"mode\": $1}" ] && ok "$2" || bad "$2: $now"; }
t_pin() { # What asks for a PIN when the person chose that, and what never does.
  local type=/home/crumpet/type
  fresh; publish "$v2"
  chosen null "nothing chosen yet"
  protect 12 choose ask | grep -q "at least 4" && ok "refused a short PIN" || bad "took a short PIN"
  protect 2580 choose ask; chosen '"ask"' "asks from now on"
  protect 1111 choose open | grep -q "not the PIN" && ok "it takes the PIN to stop asking" || bad "no word about the PIN"
  chosen '"ask"' "still asks"
  sh "runuser -u crumpet -- cat /var/lib/crumpet-os/protection/pin; echo \$?" | grep -qx 1 && ok "programs cannot read it" || bad "programs can read it"
  installed "$v2"; restart; settled "$v2"
  sh "echo $(base64 -w0 "$top/tools/type-pin.py") | base64 -d > $type; chmod 755 $type"
  # The home screen's own window for passwords comes before a terminal, and nobody can type there.
  # Crumpet's own is one program with that window, so a TV takes Bigscreen for this.
  if [ "$edition" = tv ]; then
    screen=plasmashell; person crumpet-home-switch bigscreen; start
    for _ in $(seq 30); do sh "pgrep -u crumpet -f polkit-kde-auth" >/dev/null && break; sleep 2; done
  fi
  sh "systemctl --user -M crumpet@ stop plasma-polkit-agent; pkill -f polkit-kde-auth"
  person crumpet-os-update rollback; is waiting null
  person $type 1111 crumpet-os-update rollback; is waiting null
  person $type 2580 crumpet-os-update rollback; is waiting "$v1"
  person crumpet-os-update again; is waiting null
  refuses "needs the PIN" add htop
  refuses "needs the PIN" install without htop
  person crumpet-os-update automatic off; is automatic install
  person crumpet-os-update automatic look; is automatic look
  protect 1379 lock-screen choose ask; right 1379 lock-screen && ok "the lock screen has its own" || bad "the lock screen's PIN does not work"
  protect 2580 lock-screen check | grep -q "not the PIN" && ok "and takes no other" || bad "it took the other PIN"
  # The clock cannot be set while something keeps the time. Nobody can switch that off for good: /etc is read-only.
  sh "systemctl stop systemd-timesyncd"
  for _ in $(seq 6); do protect 0000 lock-screen check; done | grep -q "Try again in" && ok "guessing takes ever longer" || bad "guessing is free"
  local now _; now=$(sh "date '+%F %T'")
  person timedatectl set-time 2031-01-01
  [ "$(sh "date +%Y")" = 2031 ] && ok "the clock is years ahead" || bad "the clock could not be set"
  protect 0000 lock-screen check | grep -q "Try again in" && ok "the wait stays as it is" || bad "the wait changed"
  person "timedatectl set-time '$now'"; sleep 31
  right 1379 lock-screen && ok "after the wait the right one works" || bad "the right PIN does not work after the wait"
  person crumpet-os-reset --erase-everything; sleep 20
  chosen '"ask"' "erasing asks too"
  [ "$edition" != tv ] || screen=crumpet-home # After erasing, nobody has chosen anything.
  erase "$type 2580"; chosen null "erased with the PIN"
}

repair_shows() { # WHEN: waits for the repair screen, and a moment for the keys to work.
  local _
  for _ in $(seq 200); do
    sleep 3; vm shot "$work/screen.png" 2>/dev/null && "$top/tools/shows-repair.py" "$work/screen.png" && { ok "the repair screen comes $1"; sleep 3; return; }
  done
  bad "no repair screen $1"
  exit 1 # Every key after it would go to something else.
}
gone() { # WHEN: the home screen is there, and the repair screen is not.
  start; sleep 5; vm shot "$work/screen.png"; "$top/tools/shows-repair.py" "$work/screen.png" && bad "still the repair screen $1" || ok "the home screen comes $1"
}
chooses() { # KEY...: goes there and presses OK, and waits for the page after that.
  vm key "$@"; vm shot "$work/before.png"; vm key ret
  # Until it is ready for keys again. Before that, nothing on it is in orange.
  for _ in $(seq 60); do
    vm shot "$work/screen.png"
    ! cmp -s "$work/before.png" "$work/screen.png" && "$top/tools/shows-repair.py" "$work/screen.png" && return
    sleep 1
  done
  bad "no next page after $*"; exit 1
}
t_repair() { # What someone sees who has no second computer, and that a few keys are enough.
  # What keeps Plasma waiting. Crumpet's own home screen for the TV comes after a unit instead.
  local file=.config/plasma-workspace/env/stuck.sh stuck='mkdir -p .config/plasma-workspace/env; echo sleep infinity > .config/plasma-workspace/env/stuck.sh'
  if [ "$edition" = tv ]; then
    file=.config/systemd/user/stuck.service stuck='mkdir -p .config/systemd/user/crumpet-home.target.d
      printf "[Service]\nType=oneshot\nExecStart=sleep infinity\n" > .config/systemd/user/stuck.service
      printf "[Unit]\nRequires=stuck.service\nAfter=stuck.service\n" > .config/systemd/user/crumpet-home.target.d/stuck.conf'
  fi
  fresh; sh "echo kept > /home/crumpet/file; sync"
  say "  the plug is pulled during three starts"
  local before n since
  counts() { # N: this start is counted as that, before the home screen is there
    local now; now=$(sh "for _ in \$(seq 50); do [ \"\$(cat /var/lib/crumpet-os/starts)\" = $1 ] && break; sleep 0.2; done; cat /var/lib/crumpet-os/starts 2>&1")
    [ "$now" = "$1" ] && ok "$1 without a home screen" && return
    bad "that was not counted as $1: ${now:-no answer}"; inside crumpet-os-starts crumpet-os-graphics crumpet-os-home sddm
  }
  restart; counts 1
  restart # A proper restart does not count.
  for n in 1 2 3; do counts $n; before=$(boot); unplug; [ $n = 3 ] || restarted "$before" 60; done
  repair_shows "after that"; vm key ret; since=$SECONDS; gone "with one press"
  [ $((SECONDS - since)) -lt 115 ] && ok "and not by itself" || bad "it took as long as without a press"
  [ "$(sh "for _ in \$(seq 50); do test -e /var/lib/crumpet-os/starts || break; sleep 1; done; test -e /var/lib/crumpet-os/starts || echo gone")" = gone ] && ok "it counts from the beginning" || bad "it still counts"

  say "  a setting keeps the home screen from starting"
  sh "cd /home/crumpet && echo $(base64 -w0 <<< "$stuck") | base64 -d | runuser -u crumpet -- sh; sync; systemctl reboot"
  repair_shows "when there is no home screen"; chooses down; vm key down ret
  gone "with fresh settings"
  sh "ls /home/crumpet/.before-repair/*/$file" | grep -q stuck && ok "the old settings are kept" || bad "the old settings are lost"

  say "  the data partition cannot be opened"
  # As if there were a version with changes, which is only right as long as this folder can be seen.
  sh "mkdir /var/lib/crumpet-os/tested; echo x > \$(bootctl -x)/EFI/Linux/crumpet-os_$v1.1.efi"
  # The first of its superblocks. There are copies.
  unplug "sync; dd if=/dev/zero of=/dev/mapper/crumpet-data bs=4K seek=16 count=1 oflag=direct"
  repair_shows "without the data"; chooses down; vm key down ret
  gone "after repairing it"
  [ "$(sh "cat /home/crumpet/file")" = kept ] && ok "files kept" || bad "files lost"
  sh "rm \$(bootctl -x)/EFI/Linux/crumpet-os_$v1.1.efi && rmdir /var/lib/crumpet-os/tested && echo there" | grep -q there && ok "the version with changes is kept" || bad "the version with changes is gone"

  say "  a bad spot where the key is"
  # The first copy of what locks it (cryptsetup luksDump).
  before=$(boot); unplug "sync; dd if=/dev/zero of=/dev/disk/by-partlabel/crumpet-data bs=4K seek=8 count=60 oflag=direct"
  restarted "$before" 60; start; [ "$(sh "cat /home/crumpet/file")" = kept ] && ok "files kept" || bad "files lost"
  copy() { sh "printf crumpet | cryptsetup open --test-passphrase --key-slot $1 --key-file - /dev/disk/by-partlabel/crumpet-data; echo \$?"; }
  [ "$(copy 0) $(copy 1)" = "2 0" ] && ok "with the second copy of the key" || bad "the first copy was not damaged, or the second is gone"

  say "  the system partition cannot be opened"
  publish "$v2"; installed "$v2"; restart; settled "$v2"
  unplug "dd if=/dev/zero of=/dev/disk/by-partlabel/crumpet-os_$v2 bs=1M count=8 oflag=direct"
  repair_shows "without a system" # Nobody presses anything.
  start; settled "$v1"; is went_back_from "$v2"
  [ "$(sh "cat /home/crumpet/file")" = kept ] && ok "files kept" || bad "files lost"

  say "  the PIN is forgotten"
  protect 2580 choose ask; chosen '"ask"' "a PIN is asked"
  running() { sh "grep populated /sys/fs/cgroup/user.slice/cgroup.events"; }
  [ "$(running)" = "populated 1" ] && ok "programs of the person run" || bad "no programs of the person: $(running)"
  sh "systemctl set-environment CRUMPET_FORGOT_WAIT=90; systemctl start --no-block crumpet-os-repair"
  # The last four are to erase, the details, turning off and the language.
  repair_shows "when asked for"
  [ "$(running)" = "populated 0" ] && ok "no program of the person runs meanwhile" || bad "programs of the person run meanwhile: $(running)"
  sh "timeout 20 systemctl start user@1000"; [ "$(running)" = "populated 0" ] && ok "and none can be started" || bad "one was started"
  chooses down down down down down down down down down down up up up up; chooses down
  local mode _; mode=$(sh "cat /var/lib/crumpet-os/protection/mode")
  [ "$mode" = ask ] && ok "the PIN is there until the wait is over" || bad "the PIN is $mode before the wait is over"
  for _ in $(seq 60); do sleep 3; mode=$(sh "cat /var/lib/crumpet-os/protection/mode"); [ "$mode" = open ] && break; done
  [ "$mode" = open ] && ok "it is switched off after it" || bad "it is still there after it"
  # Until then nothing on the page takes a key.
  for _ in $(seq 30); do sh "pgrep -f 'protect forget'" >/dev/null || break; sleep 1; done; repair_shows "with the news"
  chooses; vm key ret; gone "after that"; is news.kind pin_off
  [ "$(sh "cat /home/crumpet/file")" = kept ] && ok "files kept" || bad "files lost"

  say "  erasing from there"
  protect 2580 choose ask; chosen '"ask"' "a PIN is asked"
  unplug "echo 3 > /var/lib/crumpet-os/starts; sync"
  # From the first digit it is three down and two to the right to OK.
  local confirm="down down down right right"
  repair_shows "again"; chooses down down down down down down down down down up up up; chooses down
  chooses 1 1 1 1 $confirm && ok "a wrong PIN is refused"
  vm key 2 5 8 0 $confirm ret
  gone "after erasing"
  [ "$(sh "test -e /home/crumpet/file || echo gone")" = gone ] && ok "the files are gone" || bad "the files are still there"

  say "  erasing when the data is lost anyway"
  settled "$v1"; unplug "sync; blkdiscard -fz -l 256M /dev/disk/by-partlabel/crumpet-data"
  repair_shows "without any data"; chooses down down down down down down down down down up up up; vm key down ret
  gone "after erasing that"; settled "$v1"
  sh "touch /home/crumpet/new && ls /home/crumpet/new" | grep -q new && ok "a new home folder" || bad "no home folder"
}

# The partitions of another system on the same disk, after the first two: what the list says of them, and all that is in them.
theirs() {
  local one; sh sync
  for one in 2 3 4 5 6; do
    sfdisk --json "$work/vm/disk.raw" | jq -c ".partitiontable.partitions[$one]" | tee "$work/one"
    dd if="$work/vm/disk.raw" bs=1M iflag=skip_bytes,count_bytes skip="$(jq '.start * 512' "$work/one")" count="$(jq '.size * 512' "$work/one")" status=none | sha256sum
  done
}
untouched() { # WHEN
  local now; now=$(theirs)
  [ "$(wc -l <<< "$others")" = 10 ] && [ "$now" = "$others" ] && ok "the other system is as it was $1" || { bad "the other system was changed $1"; diff <(echo "$others") <(echo "$now"); }
}
t_beside() { # Another Linux on the same disk, which was there before Crumpet OS started for the first time.
  local disk=$work/beside.raw part=$work/part n others
  vm quit 2>/dev/null; cp --sparse=always "$one" "$disk"; truncate -s 32G "$disk"
  # Its system, its /var, swap, /srv and its own place for start files. The first has no name, as is common.
  printf '%s\n' "size=3GiB, type=4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709" "size=1GiB, type=4D21B016-B534-45C2-A9FB-5C16E091FD2D, name=other-var" \
    "size=1GiB, type=0657FD6D-A4AB-43C4-84E5-0933C84B4F4F, name=other-swap" "size=1GiB, type=3B8F8425-20E0-4F3B-907F-1A25A76F98E8, name=other-srv" \
    "size=512MiB, type=BC13C2FF-59E6-4262-A352-B275FD6F7172, name=other-boot" | sfdisk -q --append "$disk"
  for n in 3 4 5 6 7; do
    rm -f "$part"; truncate -s "$(sfdisk --json "$disk" | jq ".partitiontable.partitions[$n - 1].size * 512")" "$part"
    case $n in
      5) mkswap -q "$part"; printf 'S1SUSPEND\0' | dd of="$part" bs=1 seek=4086 conv=notrunc status=none ;; # It sleeps, with everything that was open.
      7) mkfs.fat "$part" > /dev/null ;;
      *) mkfs.ext4 -q "$part" ;;
    esac
    dd if="$part" of="$disk" bs=1M oflag=seek_bytes seek="$(sfdisk --json "$disk" | jq ".partitiontable.partitions[$n - 1].start * 512")" conv=notrunc,sparse status=none
  done
  mkdir -p "$work/vm"; ln -f "$disk" "$work/vm/disk.raw"; others=$(theirs); rm "$part"
  rm "$work/vm/disk.raw"; vm start "$disk" 1280 720; rm "$disk"; start
  untouched "after the first start"
  [ "$(sh "swapon --show=NAME --noheadings")" = /dev/zram0 ] && ok "its swap is not used" || bad "swap: $(sh "swapon --show=NAME --noheadings")"
  [ "$(sh "findmnt -n /srv || echo none")" = none ] && ok "its folders are not opened" || bad "its /srv is opened"
  [ "$(sh 'ls $(bootctl -x)/EFI/Linux')" = "crumpet-os_$v1.efi" ] && ok "the start files are ours" || bad "start files: $(sh 'bootctl -x; ls $(bootctl -x)/EFI/Linux')"
  publish "$v2"; installed "$v2"; restart; settled "$v2"; untouched "after an update"
  changed "$v2.1" add htop; restart; settled "$v2.1"; has htop; untouched "after adding a package"
  sh "echo mine > /home/crumpet/file"; erase; settled "$v2"; has_not htop; untouched "after erasing"
}

for t in "${@:-update menu switch signature key broken next freeze power name network full quiet own held newest settings repair reset erase pin beside}"; do for t in $t; do say "$t"; declare -F "t_$t" >/dev/null || { bad "there is no test called $t"; continue; }; ("t_$t"; exit $failed) || failed=1; done; done
[ $failed = 0 ] && say "All as it should be." || say "Something failed."
exit $failed
