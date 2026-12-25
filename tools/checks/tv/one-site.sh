# A child's website: Crumpet Browser on one page, for a child. The page here stands in for the real one, which needs
# the internet. Once it is told to, it tries to lead to another website, and says that it is still there if it is.
# This runs after family.sh, and uses what is defined there.
place=$(mktemp -d)
cat > "$place/index.html" <<'END'
<title>Cartoons here</title><style>body { background: linear-gradient(#8a3f6b, #2a6fb0) }</style><h1>Cartoons</h1>
<script>
const go = setInterval(async () => {
  if (!(await fetch("/go")).ok) return
  clearInterval(go)
  setInterval(() => fetch("/stays"), 1000)
  location.href = "http://localhost:8017/elsewhere"
}, 1000)
</script>
END
chown -R crumpet: "$place"
as_user --unit=try-cartoons sh -c "exec python3 -m http.server 8017 --bind 127.0.0.1 --directory '$place' 2> '$place/log'"
serves() { curl -fsS --noproxy '*' http://127.0.0.1:8017/ | grep -q Cartoons; }
check "there is a website for children" wait_for 30 serves

check "a PIN is chosen for a child again" pin '2580\n' choose ask
check "a child gets that website" granted "$(child '"io.github.oncrumpet.home.only.youtubekids"')"
sam=$(crumpet-os-family status | python3 -c 'import json, sys; print(json.load(sys.stdin)["children"][0]["id"])')
check "the home screen learns that there are children" renew
# Once this is closed, it knows that the child has the TV.
open_photos --unit=try-before
check "a grown-up has something open" wait_for 60 has_window photos
check "the child has the TV" granted "{\"do\": \"be\", \"who\": \"$sam\"}"
check "which the home screen has heard" wait_for 60 photos_gone try-before
as_user --unit=try-only /usr/lib/crumpet-home/one-site youtubekids http://127.0.0.1:8017/ "Only this one"
# The browser gives its window this name only while a website of its own is in front.
check "the website opens in a window" wait_for 90 has_window "Only this one"
asked_for() { grep -q "GET $1 " "$place/log"; }
echo > "$place/go"
check "it tries to lead elsewhere, and is still there" wait_for 60 asked_for /stays
nowhere_else() { cat "$place/log" && ! asked_for /elsewhere; }
check "no other website was opened" nowhere_else
# Taken for the grown-ups' browser, it would be closed by now.
only_runs() { pgrep -u crumpet -f 'user-data-dir=.*/crumpet-only-youtubekids'; }
only_gone() { ! only_runs; }
only_stays() { local _; for _ in {1..8}; do sleep $((2 * slower)); only_runs || return 1; done; }
check "the home screen lets it stay" only_stays
echo "CHECK shot cartoons"; sleep 8
check "a grown-up comes" granted '{"do": "unlock", "pin": "2580"}'
check "and takes it away" granted "$(child "" "\"id\": \"$sam\", ")"
check "the PIN is over once more" granted '{"do": "lock"}'
check "it is closed" wait_for 60 only_gone
check "the grown-up has the PIN" granted '{"do": "unlock", "pin": "2580"}'
check "and the TV" granted '{"do": "be", "who": "grown"}'
check "the child is removed again" granted "{\"do\": \"remove\", \"who\": \"$sam\"}"
check "the PIN is switched off again" pin '2580\n' choose open
# It asks every ten seconds who is there, and until then it would close what the next checks open.
check "the home screen learns that the grown-up is back" renew
pkill -u crumpet -f crumpet-only-youtubekids
systemctl --machine=crumpet@.host --user stop try-cartoons
rm -rf "$place" /var/home/crumpet/.config/crumpet-only-youtubekids
