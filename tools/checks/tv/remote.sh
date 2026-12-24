# A phone as remote. What a phone may do is tested while it is built. Here a stand-in for a phone,
# with an address of its own in the TV's network, gets the page and presses a real key.
remote_tv=$(ip -4 -o addr show scope global | awk '{ sub("/.*", "", $4); print $4; exit }')
remote_phone=${remote_tv%.*}.$(( (${remote_tv##*.} + 60) % 250 + 1 ))
remote_file=/var/home/crumpet/.var/app/io.github.oncrumpet.remote/phones.json
ip netns add phone
ip link add tophone type veth peer name totv netns phone
ip link set tophone up
ip route add "$remote_phone/32" dev tophone
ip -n phone addr add "$remote_phone/32" dev totv
ip -n phone link set totv up
ip -n phone link set lo up # for its web server, further down
ip -n phone route add "$remote_tv/32" dev totv
remote_log() { ip -4 -o addr; ss -ltnp; journalctl -b --no-pager _SYSTEMD_USER_UNIT="$1"; }
# In English, since its window is found by its name, and the device speaks French by now.
open_remote() { as_user --unit="$1" --setenv=LC_ALL=en_US.UTF-8 --setenv=LANGUAGE=en crumpet-remote; }
open_remote try-remote
check "Phone as remote opens a window" wait_for 60 has_window "phone as remote"
sleep $((5 * slower))
echo "CHECK shot remote"; sleep 8
# Only while the code is on the screen, so with no other window in front.
phone_page() { ip netns exec phone curl -sf -m 5 "http://$remote_tv:2468/" | grep '<title>'; }
gets_page() { wait_for 20 phone_page || { remote_log try-remote.service; false; }; }
check "a phone gets its page" gets_page
not_itself() { phone_page && ! curl -sf -m 5 "http://$remote_tv:2468/"; }
check "a program on the TV does not" not_itself
systemctl --machine=crumpet@.host --user stop try-remote
# The next day: a phone that was paired before, and nobody opens anything on the TV.
person mkdir -p "${remote_file%/*}"
echo '[{"id": "check", "name": "Phone", "key": "MDEyMzQ1Njc4OWFiY2RlZjAxMjM0NTY3ODlhYmNkZWY=", "seen": "2026-12-24T00:00:00Z"}]' | as_user --pipe --wait tee "$remote_file"
with_session() { person systemctl --user show -p Wants graphical-session.target | tee /dev/stderr | grep -q crumpet-remote.service; }
check "the session is told to start it" with_session
person systemctl --user start crumpet-remote.service
# phone_says WHAT...: as JSON, one after the other
phone_says() {
  ip netns exec phone python3 - "$remote_tv" "$@" <<'PY'
import base64, ctypes, glob, json, os, socket, struct, sys
sodium = ctypes.CDLL(glob.glob("/usr/lib/libsodium.so.*")[0])
secret, mine = b"0123456789abcdef" * 2, os.urandom(32)
def made(size, how, *given):
    out = ctypes.create_string_buffer(size)
    assert how(out, *given) == 0
    return out.raw
def exactly(size):
    got = b""
    while len(got) < size:
        part = tv.recv(size - len(got))
        assert part, "the TV hung up"
        got += part
    return got
def send(kind, what):
    mask = os.urandom(4)
    size = bytes([0x80 | len(what)]) if len(what) < 126 else b"\xfe" + struct.pack(">H", len(what))
    tv.sendall(bytes([0x80 | kind]) + size + mask + bytes(c ^ mask[i % 4] for i, c in enumerate(what)))
def hear():
    size = exactly(2)[1]
    return exactly(struct.unpack(">H", exactly(2))[0] if size == 126 else size)
sent = 0
def say(what):
    global sent
    plain = json.dumps(what).encode()
    send(2, made(len(plain) + 16, sodium.crypto_secretbox_easy, plain, ctypes.c_ulonglong(len(plain)), struct.pack("<Q16x", sent), keys[:32]))
    sent += 1
where = sys.argv[1] + ":2468"
tv = socket.create_connection((sys.argv[1], 2468), 10)
tv.sendall(f"GET /talk HTTP/1.1\r\nHost: {where}\r\nOrigin: http://{where}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
           f"Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\n\r\n".encode())
head = b""
while not head.endswith(b"\r\n\r\n"):
    head += exactly(1)
assert b" 101 " in head, head
ours = made(32, sodium.crypto_scalarmult_base, mine)
send(1, json.dumps({"who": "check", "key": base64.b64encode(ours).decode()}).encode())
theirs = base64.b64decode(json.loads(hear())["key"])
every = b"crumpet-remote keys " + secret + made(32, sodium.crypto_scalarmult, mine, theirs) + ours + theirs
keys = made(64, sodium.crypto_hash_sha512, every, ctypes.c_ulonglong(len(every)))
say({"t": "hello"})
sealed = hear()
said = json.loads(made(len(sealed) - 16, sodium.crypto_secretbox_open_easy, sealed, ctypes.c_ulonglong(len(sealed)), bytes(24), keys[32:]))
print(said)
assert said["t"] == "in" and said["steers"]
heard = 1
def answer(kind):
    """Waits for one, which comes when the TV has done it, perhaps after others."""
    global heard
    while True:
        sealed = hear()
        got = json.loads(made(len(sealed) - 16, sodium.crypto_secretbox_open_easy, sealed, ctypes.c_ulonglong(len(sealed)), struct.pack("<Q16x", heard), keys[32:]))
        heard += 1
        print(got)
        if got["t"] == kind:
            return got
for what in map(json.loads, sys.argv[2:]):
    say(what)
    # The TV first asks whether a child is there, and forgets the link if the phone goes meanwhile.
    if what["t"] == "open":
        assert answer("opened")["ok"]
say({"t": "there"})
answer("here")
PY
}
press_back() { phone_says '{"t": "key", "key": "back", "down": true}' '{"t": "key", "key": "back", "down": false}'; }
comes_back() { wait_for 20 press_back || { remote_log crumpet-remote.service; false; }; }
check "a phone that was paired before gets in" comes_back
open_remote try-again
check "its window opens again" wait_for 60 has_window "phone as remote"
# Again and again, as a window that just opened may not have the keyboard yet.
# KWin has to have answered: no answer is not a closed window.
is_closed() {
  local windows
  windows=$(bus call org.kde.KWin /WindowsRunner org.kde.krunner1 Match s "phone as remote") || return 1
  echo "$windows"
  ! grep -qi "phone as remote" <<<"$windows"
}
back_closes() { press_back && wait_for 4 is_closed; }
check "the phone presses Back, and the window closes" wait_for 40 back_closes
# A web address from the phone, on a web server that only the TV can reach.
remote_web=$(mktemp -d)
echo "<title>From the phone</title>" > "$remote_web/from-the-phone.html"
ip netns exec phone python3 -u -m http.server --bind "$remote_phone" --directory "$remote_web" 8080 > "$remote_web.log" 2>&1 &
remote_server=$!
check "the phone's web server answers" wait_for 20 ip netns exec phone curl -sf -m 5 -o /dev/null "http://$remote_phone:8080/"
check "the TV says that it opens a web address" phone_says "{\"t\": \"open\", \"link\": \"http://$remote_phone:8080/from-the-phone.html?a=\$HOME&b=%25n\"}"
was_opened() { grep -F 'GET /from-the-phone.html?a=$HOME&b=%25n ' "$remote_web.log"; }
opens_links() { wait_for 60 was_opened || { cat "$remote_web.log"; remote_log crumpet-remote.service; journalctl -b --no-pager _SYSTEMD_USER_SLICE=app.slice | tail -40; false; }; }
check "a web address from the phone opens in the browser" opens_links
person systemctl --user stop 'app-io.github.oncrumpet.browser@*'
kill "$remote_server"
rm -rf "$remote_web" "$remote_web.log"
person systemctl --user stop crumpet-remote.service
rm -rf "${remote_file%/*}"
ip netns del phone
ip link del tophone 2>/dev/null || true
