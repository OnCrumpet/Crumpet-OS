#!/bin/bash
# A home screen that keeps stopping, with stand-ins for everything that session/start calls: what
# comes instead depends on who has the device.
place=$(mktemp -d) && trap 'rm -rf "$place"' EXIT
for name in dbus-update-activation-environment systemctl sleep; do printf '#!/bin/sh\n' > "$place/$name"; done
# Ends well at the eighth time, or this would never end.
printf '#!/bin/bash\necho "home $*" >> "$place/did"; [ "$(grep -c ^home "$place/did")" -ge 8 ]\n' > "$place/crumpet-home"
printf '#!/bin/bash\nexit $guards\n' > "$place/crumpet-os-family"
printf '#!/bin/bash\necho "switch $*" >> "$place/did"\n' > "$place/crumpet-home-switch"
chmod +x "$place"/*
export place guards PATH=$place:$PATH
bad=0
try() { # what crumpet-os-family says, how often home starts, how often Bigscreen comes, for whom
  rm -f "$place/did"; guards=$1
  # As a child of a process that stays, as KWin does. exec would make that the script itself.
  timeout 60 bash -c '"$0"; exit' "$(dirname "$0")/../session/start" 2>/dev/null
  local homes switches
  homes=$(grep -c ^home "$place/did") switches=$(grep -c '^switch --only-set bigscreen' "$place/did")
  [ "$homes $switches" = "$2 $3" ] || { echo "$4: home $homes times and Bigscreen $switches, not $2 and $3"; bad=1; }
  grep -qx "home --as-shipped" "$place/did" || { echo "$4: the person's own changes were not left out"; bad=1; }
}
try 10 4 1 "a grown-up"
try 1 8 0 "a question that failed"
try 0 8 0 "a child"
try 3 8 0 "no answer"
try 127 8 0 "no program to ask"
exit $bad
