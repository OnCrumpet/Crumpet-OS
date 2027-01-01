# The screen at the ear. Has what calls.sh has. No machine here has the sensor for it, so this stands in for the program
# that speaks for sensors: SIGUSR1 is a cheek, SIGUSR2 is none. Plain sockets, as the image has nothing else for D-Bus.
cat > /run/pretend-ear.py <<'PY'
import os, signal, socket, struct

bus = socket.socket(socket.AF_UNIX)
bus.connect("/run/dbus/system_bus_socket")
bus.sendall(b"\0AUTH EXTERNAL " + str(os.getuid()).encode().hex().encode() + b"\r\n")
assert bus.recv(100).startswith(b"OK")
bus.sendall(b"BEGIN\r\n")
near, serial = False, 0
pad = lambda data, to: data + b"\0" * (-len(data) % to)
text = lambda s: struct.pack("<I", len(s)) + s.encode() + b"\0"

def send(kind, fields, signature="", body=b""):
    global serial
    serial += 1
    packed = b""
    for code, sort, value in fields + ([(8, "g", signature)] if signature else []):
        packed = pad(packed, 8) + bytes([code, 1]) + sort.encode() + b"\0"
        packed = pad(packed, 4) + (struct.pack("<I", value) if sort == "u" else bytes([len(value)]) + value.encode() + b"\0" if sort == "g" else text(value))
    bus.sendall(pad(struct.pack("<cBBBIII", b"l", kind, 0, 1, len(body), serial, len(packed)) + packed, 8) + body)

def call(member, signature="", body=b""):
    send(1, [(1, "o", "/org/freedesktop/DBus"), (2, "s", "org.freedesktop.DBus"), (3, "s", member), (6, "s", "org.freedesktop.DBus")], signature, body)

def becomes(value):
    global near
    near = value
    body = pad(text("net.hadess.SensorProxy"), 4)
    entry = text("ProximityNear") + b"\x01b\0"
    entry = pad(entry, 4) + struct.pack("<I", near)
    body = pad(body + struct.pack("<I", len(entry)), 8) + entry + struct.pack("<I", 0)
    send(4, [(1, "o", "/net/hadess/SensorProxy"), (2, "s", "org.freedesktop.DBus.Properties"), (3, "s", "PropertiesChanged")], "sa{sv}as", body)
    print("near" if near else "far", flush=True)

def exactly(n):
    data = b""
    while len(data) < n:
        data += bus.recv(n - len(data)) or exit("The bus is gone")
    return data

signal.signal(signal.SIGUSR1, lambda *_: becomes(True))
signal.signal(signal.SIGUSR2, lambda *_: becomes(False))
call("Hello")
call("RequestName", "su", pad(text("net.hadess.SensorProxy"), 4) + struct.pack("<I", 4))
while True:
    head = exactly(16)
    order = "<" if head[:1] == b"l" else ">"
    length, number, size = struct.unpack(order + "III", head[4:])
    fields, body, at, said = exactly(size + -size % 8), exactly(length), 0, {}
    while at < size:
        at += -at % 8
        code, sort, at = fields[at], chr(fields[at + 2]), at + 4
        if sort == "g":
            said[code], at = fields[at + 1:at + 1 + fields[at]].decode(), at + fields[at] + 2
        else:
            at += -at % 4
            n, at = struct.unpack_from(order + "I", fields, at)[0], at + 4
            if sort == "u":
                said[code] = n
            else:
                said[code], at = fields[at:at + n].decode(), at + n + 1
    if head[1] != 1:
        continue
    print(said.get(3), flush=True)
    answer = [(5, "u", number), (6, "s", said[7])]
    if said.get(3) == "Get":
        send(2, answer, "v", b"\x01b\0\0" + struct.pack("<I", b"HasProximity" in body or b"ProximityNear" in body and near))
    else:
        send(2, answer)
PY
systemctl stop iio-sensor-proxy 2>/dev/null
systemd-run --quiet --unit=pretend-ear python3 -u /run/pretend-ear.py
ear() { systemctl kill -s "$1" pretend-ear; }
check "what watches for an ear runs" wait_for 30 pgrep -u crumpet -x crumpet-ear
touched
check "the screen is on before a call" wait_for 10 screen_is on
echo "CHECK hands off"; sleep 3 # A key lights the screen, and check.py presses one each minute.
ear USR1; sleep $((3 * slower))
check "a hand over the phone does nothing without a call" screen_is on
ear USR2
check "someone is called once more" app CallUtils dial ss "$(modem)" "$someone"
check "they answer again" wait_for 30 calls "(active)"
ear USR1
check "the screen goes off at the ear" wait_for 20 screen_is off
ear USR2
check "and comes back" wait_for 20 screen_is on
ear USR1
check "and goes off again" wait_for 20 screen_is off
echo "CHECK modem hangup"
check "they hang up" wait_for 30 no_calls
sleep $((3 * slower)) # What would light it comes a moment after the call.
check "it stays off while the phone is still at the ear" screen_is off
ear USR2
check "the screen is there when the phone is taken down" wait_for 20 screen_is on
systemctl stop pretend-ear
echo "CHECK hands on"
