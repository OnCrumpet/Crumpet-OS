#!/bin/bash
# A home screen that keeps stopping, with stand-ins for everything that session/start calls: what
# comes instead depends on who has the device.
place=$(mktemp -d) && trap 'rm -rf "$place"' EXIT
for name in dbus-update-activation-environment systemctl sleep; do printf '#!/bin/sh\n' > "$place/$name"; done
# Ends well at the eighth time, or this would never end.
printf '#!/bin/bash\necho "home $*" >> "$place/did"; [ "$(grep -c ^home "$place/did")" -ge 8 ]\n' > "$place/crumpet-home"
printf '#!/bin/bash\nexit $guards\n' > "$place/crumpet-os-family"
printf '#!/bin/bash\necho "switch $*" >> "$place/did"\n' > "$place/crumpet-home-switch"
printf '#!/bin/sh\necho "$*" >> "$place/told"\n' > "$place/busctl"
chmod +x "$place"/*
export place guards PATH=$place:$PATH
bad=0
try() { # what crumpet-os-family says, how often home starts, how often Bigscreen comes, for whom
  rm -f "$place/did"; guards=$1
  # As a child of a process that stays, as KWin does. exec would make that the script itself.
  timeout 60 bash -c '"$0"; exit' "$(dirname "$0")/../session/start" 2>/dev/null
  local homes switches
  homes=$(grep -c ^home "$place/did") switches=$(grep -c '^switch --stopped' "$place/did")
  [ "$homes $switches" = "$2 $3" ] || { echo "$4: home $homes times and Bigscreen $switches, not $2 and $3"; bad=1; }
  grep -qx "home --as-shipped" "$place/did" || { echo "$4: the person's own changes were not left out"; bad=1; }
}
try 10 4 1 "a grown-up"

# A portal that came before the session's surroundings were known is started anew, after they are.
printf '#!/bin/sh\necho "${0##*/} $*" >> "$place/did"\n' | tee "$place/systemctl" > "$place/dbus-update-activation-environment"
try 10 4 1 "a portal"
portal=$(grep -E "^dbus-update|portal|start crumpet-home.target" "$place/did" | grep -v " stop " | tr '\n' ',')
[ "$portal" = "dbus-update-activation-environment --systemd --all,systemctl --user --no-block try-restart xdg-desktop-portal.service,systemctl --user start crumpet-home.target," ] ||
  { echo "The portal is not started anew at the right time: $portal"; bad=1; }
printf '#!/bin/sh\n' | tee "$place/systemctl" > "$place/dbus-update-activation-environment"
try 1 8 0 "a question that failed"
try 0 8 0 "a child"
try 3 8 0 "no answer"
try 127 8 0 "no program to ask"

# After the first setup its last page is on the screen before anything else starts, and one that
# cannot be shown keeps nobody waiting for good.
start=$place/start; export XDG_RUNTIME_DIR=$place
sed "s|/usr/lib/crumpet-setup/cover|$place/cover|; s|/run/crumpet-setup/leaving|$place/leaving|" "$(dirname "$0")/../session/start" > "$start"
printf '#!/bin/sh\necho rest >> "$place/did"; exit 0\n' > "$place/crumpet-home"
printf '#!/bin/sh\necho >> "$place/slept"; /bin/sleep 0.05\n' > "$place/sleep"
printf '#!/bin/sh\n[ "$2" != start ] || echo target >> "$place/did"\n' > "$place/systemctl"
cover() { # what the program does, what must have happened, for whom
  rm -f "$place/did" "$place/crumpet-cover-shown"; : > "$place/slept"; touch "$place/leaving"
  printf '#!/bin/bash\n%s\n' "$1" > "$place/cover"; chmod +x "$place/cover" "$start"
  timeout 20 bash -c '"$0"; exit' "$start" 2>/dev/null
  [ "$(tr '\n' ' ' < "$place/did")" = "$2" ] || { echo "$3: $(tr '\n' ' ' < "$place/did")"; bad=1; }
}
cover '/bin/sleep 0.5; echo page >> "$place/did"; touch "$2"; /bin/sleep 5' "page target rest " "the last page comes first"
# KWin begins without an arrow, and no app may.
printf '#!/bin/sh\n[ -z "$XCURSOR_THEME$XCURSOR_SIZE" ] || echo "no arrow" >> "$place/did"; echo rest >> "$place/did"; exit 0\n' > "$place/crumpet-home"
export XCURSOR_THEME=crumpet-nothing XCURSOR_SIZE=24
cover 'exit 1' "target rest " "a last page that cannot be shown"
[ "$(wc -l < "$place/slept")" -lt 10 ] || { echo "Nothing comes, and it waited for it"; bad=1; }
cover 'exec /bin/sleep 30 > /dev/null 2>&1' "target rest " "a last page that never comes"

unset XCURSOR_THEME XCURSOR_SIZE
# What is asked of the whole system at the end asks nobody for a password: the error of that would stand on the black screen.
printf '#!/bin/sh\n[ "$1" = --user ] || echo "$*" >> "$place/system"\n' > "$place/systemctl"
timeout 20 bash -c '"$0"; exit' "$start" 2>/dev/null
[ "$(cat "$place/system")" = "--no-ask-password stop crumpet-cec-adapter@*" ] || { echo "Asked of the system at the end: $(cat "$place/system")"; bad=1; }
# A home screen that never came gave KWin no arrow back.
grep -q "KGlobalSettings notifyChange ii 5 0" "$place/told" || { echo "KWin was not told to show its arrow again"; bad=1; }

# Which home screen a sign-in leads to, while there are children. Both only
# say here that they were asked for.
printf '#!/bin/sh\necho own > "$place/did"\n' > "$place/kwin_wayland"
printf '#!/bin/sh\necho bigscreen > "$place/did"\n' > "$place/bigscreen"
chmod +x "$place/kwin_wayland" "$place/bigscreen"
sed "s|/usr/lib/plasma-dbus-run-session-if-needed|$place/bigscreen|" "$(dirname "$0")/../session/crumpet-tv-session" > "$place/session"
mkdir -p "$place/config/crumpet-home" "$place/protection/needed-by"
export XDG_CONFIG_HOME=$place/config CRUMPET_PROTECTION=$place/protection CRUMPET_RELEASE=$place/os-release
echo "IMAGE_VERSION=7" > "$place/os-release"
sign_in() { # what was chosen, what crumpet-os-family says, what comes, for whom
  : > "$place/did"; echo "$1" > "$place/config/crumpet-home/chosen"; guards=$2
  timeout 60 bash "$place/session" 2>/dev/null
  [ "$(cat "$place/did")" = "$3" ] || { echo "$4: not the home screen that should come"; bad=1; }
}
sign_in bigscreen 0 bigscreen "Bigscreen without children"
sign_in "" 0 own "nothing chosen"
printf '#!/bin/sh\n' > "$place/pkill"; chmod +x "$place/pkill"
switch=$(dirname "$0")/../session/crumpet-home-switch
kept=$place/config/crumpet-home/stopped-in memory=$place/crumpet-home-stopped-in
"$switch" --stopped
sign_in "" 0 bigscreen "Crumpet's own, which keeps stopping"
sign_in crumpet 0 bigscreen "Crumpet's own, chosen, which keeps stopping"
rm "$memory"
sign_in "" 0 bigscreen "Crumpet's own, which kept stopping before a restart"
echo "IMAGE_VERSION=70" > "$place/os-release"
sign_in "" 0 own "Crumpet's own, which kept stopping in another version"
echo "IMAGE_VERSION=7" > "$place/os-release"
# As with a full disk: the file is there, and empty.
"$switch" --stopped; : > "$kept"
sign_in "" 0 bigscreen "Crumpet's own, which keeps stopping, with a full disk"
"$switch" --stopped; "$switch" crumpet
sign_in "" 0 own "Crumpet's own, asked for again"
# KWin that stops at once, and once in between did not.
for code in 1 1 1 0 1 1 1; do
  printf '#!/bin/sh\necho own > "$place/did"; exit %s\n' $code > "$place/kwin_wayland"
  sign_in "" 0 own "KWin that stopped less than four times in a row"
done
cp "$switch" "$place/crumpet-home-switch"
sign_in "" 0 own "KWin that stops for the fourth time"
sign_in "" 0 bigscreen "KWin that stopped four times"
printf '#!/bin/sh\necho own > "$place/did"\n' > "$place/kwin_wayland"
touch "$place/protection/needed-by/family"
sign_in bigscreen 10 bigscreen "Bigscreen for a grown-up"
sign_in bigscreen 0 own "Bigscreen for a child"
sign_in bigscreen 3 own "Bigscreen without an answer"
sign_in "" 0 own "nothing chosen, for a child"
"$switch" crumpet
printf '#!/bin/sh\necho own > "$place/did"; exit 1\n' > "$place/kwin_wayland"
for _ in 1 2 3 4; do sign_in "" 0 own "KWin that stops while a child has the device"; done
sign_in "" 10 own "a grown-up after that"
"$switch" crumpet
sign_in crumpet 10 own "Crumpet's own for a grown-up"

# KWin remembers which button is whose, and Bigscreen has to find its own again.
rm -r "$place/config" "$place/protection/needed-by/family"; mkdir -p "$place/config/crumpet-home"
list=$place/config/kglobalshortcutsrc
printf '#!/bin/sh\necho own > "$place/did"; printf "[crumpet-home]\\nhome=ours\\n" > "$place/config/kglobalshortcutsrc"\n' > "$place/kwin_wayland"
has() { # the button that KWin should remember, or "no list", when
  local found; found=$(grep ^home= "$list" 2>/dev/null || { [ -e "$list" ] && echo "empty list" || echo "no list"; })
  [ "$found" = "$1" ] || { echo "$2: the buttons are '$found' and not '$1'"; bad=1; }
}
echo home=bigscreen > "$list"
sign_in crumpet 10 own "Crumpet's own, the first time"; has home=ours "in Crumpet's own"
sign_in crumpet 10 own "Crumpet's own, after a restart"
# The magnifier is led by our own home screen only.
zoom=$place/config/kwinrc; printf '[Effect-zoom]\nInitialZoom=2\nother=1\n' > "$zoom"
sign_in bigscreen 10 bigscreen "back to Bigscreen"; has home=bigscreen "back in Bigscreen"
[ "$(cat "$zoom")" = $'[Effect-zoom]\nother=1' ] || { echo "Bigscreen starts enlarged, or lost another setting"; bad=1; }
echo home=changed > "$list"; echo InitialZoom=3 >> "$zoom"
sign_in bigscreen 10 bigscreen "Bigscreen once more"; grep -qx InitialZoom=3 "$zoom" || { echo "what was enlarged in Bigscreen itself is lost"; bad=1; }; has home=changed "a button changed in Bigscreen"
sign_in crumpet 10 own "Crumpet's own, the second time"
sign_in bigscreen 10 bigscreen "back again"; has home=changed "back in Bigscreen again"
# Where nobody has seen Bigscreen yet, it makes its own.
rm "$list"
sign_in crumpet 10 own "Crumpet's own from the start"
sign_in bigscreen 10 bigscreen "Bigscreen after that"; has "empty list" "Bigscreen for the first time"
# A device where Crumpet's own had them before they were ever put away.
printf '[crumpet-home]\nhome=ours\n' > "$list"
sign_in bigscreen 10 bigscreen "Bigscreen after an update"; has "no list" "after an update, in Bigscreen"
grep -qsx home=ours "$list.before" || { echo "after an update: the list that was given up is gone for good"; bad=1; }
printf '[crumpet-home]\nhome=ours\n' > "$list"
sign_in crumpet 10 own "Crumpet's own after an update"
sign_in bigscreen 10 bigscreen "Bigscreen after that update"; has "no list" "after an update, back in Bigscreen"
# A full disk: half a list is not put away as a whole one.
echo home=bigscreen > "$list"; rm -f "$place/config/crumpet-home/bigscreen-buttons"
printf '#!/bin/bash\n[ "$1" != "$place/config/kglobalshortcutsrc" ] || { echo ho; exit 1; }\nexec "%s" "$@"\n' "$(command -v cat)" > "$place/cat"; chmod +x "$place/cat"
sign_in crumpet 10 own "Crumpet's own on a full disk"
rm "$place/cat"; hash -r
sign_in bigscreen 10 bigscreen "Bigscreen after a full disk"; has "no list" "after a full disk, back in Bigscreen"
exit $bad
