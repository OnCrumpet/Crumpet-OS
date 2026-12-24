#!/bin/bash
# Tries voice/get with a pretend curl, as there is no internet where this is built. The pretend one
# serves files from a folder and goes on from where the last one ended, as the real one does.
set -u
here=$(dirname "$(readlink -f "$0")")
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
mkdir "$work/bin" "$work/site"
cat > "$work/bin/curl" <<'END'
#!/bin/bash
while [ $# -gt 0 ]; do case $1 in -o) to=$2; shift ;; --max-filesize) most=$2; shift ;; https:*) from=$SITE/${1##*/} ;; esac; shift; done
echo "${from##*/}" >> "$SITE/asked"
[ ! -e "$SITE/offline" ] || exit 6
[ ! -e "$SITE/busy" ] || { printf 503; exit 22; }
[ ! -e "$SITE/full" ] || { echo part > "$to"; exit 23; }
[ -e "$from" ] || { printf 404; exit 22; }
[ "$(stat -c %s "$from")" -le "$most" ] || exit 63
tail -c "+$(($(stat -c %s "$to" 2>/dev/null || echo 0) + 1))" "$from" > "$to.rest"
if [ -e "$SITE/cut" ]; then head -c 3 "$to.rest" >> "$to"; rm "$to.rest"; exit 18; fi
cat "$to.rest" >> "$to"; rm "$to.rest"
END
cat > "$work/bin/sync" <<'END'
#!/bin/bash
echo "$@" >> "$SITE/synced"
END
chmod +x "$work/bin"/*
export SITE=$work/site PATH=$work/bin:$PATH XDG_DATA_HOME=$work/data CRUMPET_VOICES=$work/voices
to=$XDG_DATA_HOME/crumpet-voices
echo "a voice of some length" > "$SITE/v"
mkdir -p "$work/pack/a/b"; echo word > "$work/pack/a/b/list"; echo more > "$work/pack/a/b/other"
tar czf "$SITE/w.tgz" -C "$work/pack" a
line() { echo "$1 $2 $(stat -c %s "$SITE/$3") $(sha256sum < "$SITE/$3" | cut -d' ' -f1) https://example.org/$3 ${4:-}"; }
{ echo "# A note"; line de voice.onnx v; line ja voice.onnx v; line ja words.tgz w.tgz "*/list 2"; } > "$CRUMPET_VOICES"
bad=0
start() { rm -rf "$to" "$SITE"/{offline,busy,full,cut,asked,synced}; }
get() { "$here/get" "$1" 2> "$work/errors"; got=$?; }
is() { if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "FAILED: $1: '$2' instead of '$3'"; cat "$work/errors"; bad=1; fi; }
same() { [ "$(< "$to/$1/voice.onnx")" = "$(< "$SITE/v")" ] && echo yes; }
left() { [ ! -e "$to" ] || ls -A "$to"; }

start; get de; is "it comes" "$got $(same de) $(left)" "0 yes de"
is "it is written for good before it has its name" "$(grep -c "new-de/voice.onnx" "$SITE/synced")" 1
start; get ja; is "of an archive, only what is used stays" "$got $(cd "$to/ja" && find . -type f | sort | xargs)" "0 ./voice.onnx ./words/list"
start; touch "$SITE/offline"; get de; is "without internet it is tried again" "$got" 1
start; touch "$SITE/busy"; get de; is "with a busy site it is tried again" "$got" 1
start; touch "$SITE/cut"; get de; a=$got; rm "$SITE/cut"; get de; is "it goes on where it was cut off" "$a $got $(same de) $(wc -l < "$SITE/asked")" "1 0 yes 2"
start; mkdir -p "$to/new-de"; echo xx > "$to/new-de/voice.onnx"; get de; is "a damaged beginning is fetched afresh" "$got $(same de)" "0 yes"
start; mkdir -p "$to/new-de"; head -c 23 /dev/zero > "$to/new-de/voice.onnx"; get de; is "so is a damaged whole" "$got $(same de)" "0 yes"
start; mkdir -p "$to/de"; touch "$to/de/voice.onnx"; get de; is "an empty one is replaced" "$got $(same de)" "0 yes"
start; touch "$SITE/full"; get de; is "a full disk ends it and gets its room back" "$got $(left)" "2 "
start; exec 8>&-; mkdir -p "$to"; exec 8> "$to/lock-de"; flock -n 8; get de; is "two at once do not get in each other's way" "$got $(wc -l 2>/dev/null < "$SITE/asked")" "1 "; exec 8>&-
start; get ko; is "a language without a voice is refused" "$got $(left)" "2 "
start; (export CRUMPET_VOICES=$work/none; "$here/get" ko 2> /dev/null); is "a missing list is something else" $? 3
start; echo "another of the same size" | head -c 22 > "$SITE/v"; echo >> "$SITE/v"; get de; is "a changed one is not taken" "$got $(left)" "2 "
start; echo "one that is much, much longer than it was" > "$SITE/v"; get de; is "nor a longer one" "$got $(left)" "2 "
start; rm "$SITE/v"; get de; is "one that is gone is given up" "$got $(left)" "2 "
exit $bad
