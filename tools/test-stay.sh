#!/bin/bash
# test-stay.sh
# Checks when Crumpet OS, installed from another system, begins to be the one that the device starts ("stay"). The script is
# the real one. The firmware's list, the home screen and where things are mounted are made up.
set -uo pipefail
top=$(dirname "$(dirname "$(readlink -f "$0")")")
export WORK; WORK=$(mktemp -d); trap 'rm -rf "${WORK:?}"' EXIT
mkdir -p "$WORK"/{bin,lib,esp,setup}
stub() { cat > "$WORK/$1"; chmod +x "$WORK/$1"; }
stub bin/bootctl <<< $'#!/bin/bash\n[ ! -e "$WORK/lost" ] && echo "$WORK/esp"'
stub bin/findmnt <<< $'#!/bin/bash\necho; echo abc-1'
stub lib/home-is-up <<< $'#!/bin/bash\necho "waits" >> "$WORK/did"; [ ! -e "$WORK/dark" ]'
stub lib/other-systems <<< $'#!/bin/bash\necho "$*" >> "$WORK/did"; [ ! -e "$WORK/refuses" ]'
sed "s,/usr/lib/crumpet-os,$WORK/lib,g; s,/var/lib/crumpet-os/settings/setup,$WORK/setup," "$top/mkosi.extra/usr/lib/crumpet-os/stay" > "$WORK/stay"
export PATH=$WORK/bin:$PATH
failed=0
is() { [ "$2" = "$3" ] && echo "ok    $1" || { echo "FAIL  $1: $2, not $3"; failed=1; }; }
# after WORDS...: what it did, how it ended, and whether the first start still counts as not proven
after() { : > "$WORK/did"; bash "$WORK/stay" "$@" > "$WORK/log" 2>&1; echo "$? $(paste -sd, "$WORK/did")$([ ! -e "$WORK/esp/crumpet-once" ] || echo ", once")"; }

is "installed in any other way, nothing is done" "$(after) $(after once)" "0  0 "
touch "$WORK/esp/crumpet-once"
is "at the start the other one is first, whatever was cut off" "$(after once)" "0 start abc-1 last, once"
is "without the first setup it stays so" "$(after)" "0 , once"
touch "$WORK/setup/done" "$WORK/dark"
is "nor does it change if the home screen does not come" "$(after)" "1 waits, once"
rm "$WORK/dark"; touch "$WORK/refuses"
is "when the firmware refuses, it is tried again at the next start" "$(after)" "1 waits,start abc-1 first, once"
rm "$WORK/refuses"; touch "$WORK/lost"
is "without the start files that is said" "$(after) $(cat "$WORK/log")" "1 , once The start files were not found."
rm "$WORK/lost"
is "after the setup, with the home screen there, it stays" "$(after)" "0 waits,start abc-1 first"
is "  and that is once and for all" "$(after) $(after once)" "0  0 "
rm "$WORK/setup/done"; touch "$WORK/esp/crumpet-once" "$WORK/lib/no-setup"
is "an edition without a first setup only has to show its screen" "$(after)" "0 waits,start abc-1 first"
for unit in once stay; do
  is "crumpet-os-$unit is switched on" "$(grep -rcxh "enable crumpet-os-$unit.service" "$top/mkosi.extra/usr/lib/systemd/system-preset/10-stay.preset") $(grep -c ^WantedBy "$top/mkosi.extra/usr/lib/systemd/system/crumpet-os-$unit.service")" "1 1"
done
[ $failed = 0 ] && echo "All as it should be."; exit $failed
