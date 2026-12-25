#!/bin/bash
# A child's website, with a stand-in for the browser that writes down how it was started.
place=$(mktemp -d) && trap 'rm -rf "$place"' EXIT
here=$(cd "$(dirname "$0")/.." && pwd)
printf '#!/bin/bash\nprintf "%%s\\n" "$@" > "%s/started"\n' "$place" > "$place/crumpet-browser"
chmod +x "$place/crumpet-browser"
bad=0
bad() { echo "$1"; bad=1; }
open() { HOME=$place/$1 PATH=$place:$PATH "$here/session/one-site" cartoons https://example.org/ "Cartoons here" || bad "it did not start"; }
mkdir "$place/c1" "$place/c2"
open c1
own=$place/c1/.config/crumpet-only-cartoons
[ "$(tr '\n' ' ' < "$place/started")" = "--user-data-dir=$own --app=cartoons " ] || bad "started with: $(cat "$place/started")"

# The browser's own rules for these files: src/shared/lock.ts and apps.ts there.
shut() {
  python3 - "$own" <<'END'
import json, re, sys
lock, apps = (json.load(open(f"{sys.argv[1]}/{name}.json")) for name in ("lock", "apps"))
digits = re.compile("[0-9a-f]{32}")
assert lock["homeOnly"] is True, "every website opens"
# As long as the browser's own. Without a lock that it can read, it has none.
assert digits.fullmatch(lock["salt"]) and re.fullmatch("[0-9a-f]{64}", lock["hash"]), "the browser may take this for no lock at all"
config = json.load(open(f"{sys.argv[1]}/config.json"))
# Word for word: with one that it does not know among neverAsk, the browser asks about all of them. Without
# history, no old page of the website can be opened in a private tab, which has none of the parent's answers.
off = ("passwords", "history", "catalogue", "harmfulSites", "siteSuggestions", "keepTabs")
assert config == {"neverAsk": ["camera", "microphone", "location", "notifications"], "updates": "off", **dict.fromkeys(off, False)}, config
assert [(app["id"], app["url"], app["name"]) for app in apps["apps"]] == [("cartoons", "https://example.org/", "Cartoons here")], apps
END
}
shut || bad "it does not stay on its website"
hash() { grep -o '"hash":"[^"]*"' "$own/lock.json"; }
first=$(hash)

# What somebody changed there is over with the next start, and what the website itself keeps stays.
echo '{"saved":[{"url":"https://elsewhere.example/"}]}' > "$own/home.json"
echo '{}' > "$own/tabs.json"
echo '{"apps":[]}' > "$own/apps.json"
rm "$own/lock.json"
echo "{}" > "$own/config.json"
echo answers > "$own/Cookies"
open c1
shut || bad "what was changed there lasts"
[ "$(hash)" != "$first" ] || bad "somebody could find out the PIN"
[ ! -e "$own/home.json" ] || bad "another website is still on its first page"
[ ! -e "$own/tabs.json" ] || bad "a tab from before is still open"
[ "$(cat "$own/Cookies")" = answers ] || bad "a parent has to answer again"
open c2
# With a website that this one needs, that one and no more.
HOME=$place/c2 PATH=$place:$PATH "$here/session/one-site" cartoons https://example.org/ "Cartoons here" https://sign.example/ Sign
[ "$(python3 -c 'import json, sys; print(*(a["url"] for a in json.load(open(sys.argv[1]))["apps"]))' "$place/c2/.config/crumpet-only-cartoons/apps.json")" = "https://example.org/ https://sign.example/" ] || bad "the website that it needs is missing"
[ ! -e "$place/c2/.config/crumpet-only-cartoons/Cookies" ] || bad "children share their answers"

# Without its lock it must not open at all.
rm "$own/lock.json" "$place/started" && mkdir -p "$own/lock.json.new"
HOME=$place/c1 PATH=$place:$PATH "$here/session/one-site" cartoons https://example.org/ "Cartoons here" 2>/dev/null
[ ! -e "$place/started" ] || bad "it opens without a lock"

# The entries that start it, and the pictures and words for them.
for entry in "$here"/session/io.github.oncrumpet.home.only.*.desktop; do
  id=$(basename "$entry" .desktop)
  grep -qE '^Exec=/usr/lib/crumpet-home/one-site [a-z0-9]+ https://[^ ]+/ "[^"\\]+"( https://[^ ]+/ [A-Za-z]+)?$' "$entry" || bad "$id: $(grep ^Exec "$entry")"
  # decide::siteOf finds the entry again by the folder that this name is in.
  grep -q "^Exec=[^ ]*/one-site ${id##*.} " "$entry" || bad "$id is not known by its window"
  grep -q '^NoDisplay=true$' "$entry" || bad "$id is among the grown-ups' apps"
  sign=$(grep -A1 "id: \"$id\"" "$here/ui/Games.qml" | grep -o 'sign: "[^"]*"' | cut -d'"' -f2)
  [ -f "$here/ui/signs/$sign.svg" ] || bad "$id has no picture"
  # The same one where only an icon is shown.
  grep -qx "Icon=$id" "$entry" && grep -A1 "FILES ui/signs/$sign.svg " "$here/CMakeLists.txt" | grep -q "RENAME $id.svg" || bad "$id has no icon"
done
# Without the second one it stays black at the first visit.
grep -q ' https://www.youtubekids.com/ "YouTube Kids" https://accounts.google.com/ ' "$here/session/io.github.oncrumpet.home.only.youtubekids.desktop" || bad "YouTube Kids is not where it was tried"
exit $bad
