# The small second picture, which KWin's script places when the home screen tells it to.
# With nothing small it names no window.
says_place() {
  bus call io.github.oncrumpet.home /io/github/oncrumpet/home/corner io.github.oncrumpet.home.corner Place | tee /dev/stderr | grep -qF '\"window\":\"\"'
}
check "the home screen tells it that nothing is small" wait_for 30 says_place
# It rests on two things that KWin promises nobody: a full screen that is made small goes on believing that it
# has the whole screen, and one that is "kept below" stays under it also while it is in use. Two apps show it.
for one in small large; do
  printf 'import QtQuick\nWindow { visible: true; visibility: Window.FullScreen; title: "The %s one"; color: "%s" }\n' $one $([ $one = small ] && echo orange || echo navy) > /tmp/$one.qml
done
cat > /tmp/two.js <<'END'
const find = title => workspace.windowList().find(window => window.caption === title)
const small = find("The small one"), large = find("The large one")
small.keepAbove = true
small.frameGeometry = { x: 40, y: 40, width: 320, height: 180 }
large.keepBelow = true
workspace.activeWindow = large
END
chmod 644 /tmp/{small,large}.qml /tmp/two.js
printf 'import QtQuick\nWindow { visible: true; width: 400; height: 300; title: "The plain one" }\n' > /tmp/plain.qml; chmod 644 /tmp/plain.qml
# What KWin says about a window: field TITLE NAME
field() {
  local id; id=$(bus --json=short call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s "$1" | grep -o '{[0-9a-f-]\{36\}}' | head -n 1)
  [ -n "$id" ] && bus --json=short call org.kde.KWin /KWin org.kde.KWin getWindowInfo s "$id" | python3 -c 'import json, sys; print(json.load(sys.stdin)["data"][0][sys.argv[1]]["data"])' "$2"
}
# KWin leaves a script out without a word when something in it is wrong. Its last line makes apps fill the screen,
# so that shows it was read to the end. (KWin knows the script's shortcut from before even when it was not.)
as_user --unit=try-plain qml6 /tmp/plain.qml
fills() { local width; width=$(field "the plain one" width) && echo "$width" && [ "${width%.*}" -gt 400 ]; }
check "KWin's script gives an app the whole screen" wait_for 60 fills
systemctl --machine=crumpet@.host --user stop try-plain
as_user --unit=try-small qml6 /tmp/small.qml
check "an app has the whole screen" wait_for 60 has_window "the small one"
as_user --unit=try-large qml6 /tmp/large.qml
check "and another one after it" wait_for 60 has_window "the large one"
two() { bus call org.kde.KWin /Scripting org.kde.kwin.Scripting loadScript ss /tmp/two.js try-two && bus call org.kde.KWin /Scripting org.kde.kwin.Scripting start; }
check "one becomes small" two
is_small() { echo "$(field "the small one" width) $(field "the small one" fullscreen)" | tee /dev/stderr | grep -qE '^320(\.0)? True$'; }
check "it goes on believing that it has the whole screen" wait_for 30 is_small
over() { local small large; small=$(field "the small one" layer) && large=$(field "the large one" layer) && echo "$small over $large" && [ "$small" -gt "$large" ]; }
check "and lies over the full screen in use" over
echo "CHECK shot corner"; sleep 8
bus call org.kde.KWin /Scripting org.kde.kwin.Scripting unloadScript s try-two
systemctl --machine=crumpet@.host --user stop try-small try-large
