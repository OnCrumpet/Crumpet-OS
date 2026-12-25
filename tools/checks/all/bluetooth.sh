# Bluetooth with an adapter that is plugged in while the device runs. The kernel can make one up, and
# this answers for it, without a radio: yes to everything, and a few numbers that have to make sense.
modprobe hci_vhci
python3 - <<'PY' &
import os, signal, struct
signal.alarm(600)
adapter = os.open("/dev/vhci", os.O_RDWR)
numbers = {
    0x1001: struct.pack("<BHBHH", 9, 0, 9, 0x5F1, 0),  # version 5.0
    0x1003: bytes.fromhex("ffff8ffedbff5b87"),  # what it can do
    0x1004: bytes([0, 2]),
    0x1005: struct.pack("<HBHH", 1021, 64, 8, 1),  # room for what is sent
    0x1009: bytes.fromhex("1122334455c0"),  # its address
    0x2002: struct.pack("<HB", 251, 8),
    0x2003: bytes([1]),
}
while True:
    asked = os.read(adapter, 4096)
    if asked[0] == 1:
        said = bytes([0]) + numbers.get(struct.unpack("<H", asked[1:3])[0], b"").ljust(248, bytes(1))
        os.write(adapter, bytes([4, 14, 3 + len(said), 1]) + asked[1:3] + said)
PY
bluetooth_adapter=$!
adapter_there() { ls -d /sys/class/bluetooth/hci*; }
check "a Bluetooth adapter can be plugged in" wait_for 20 adapter_there
adapter_on() { is "$(busctl get-property org.bluez /org/bluez/hci0 org.bluez.Adapter1 Powered)" "b true" && adapter_was_on=yes; }
adapter_was_on=no
check "Bluetooth turns it on by itself" wait_for 30 adapter_on
kill "$bluetooth_adapter"
# Bluetooth has to have known it, and to answer without it.
adapter_gone() {
  local known
  [ $adapter_was_on = yes ] && known=$(busctl tree --list org.bluez) || return 1
  echo "$known"
  grep -qx /org/bluez <<<"$known" && ! grep -q hci0 <<<"$known"
}
check "and it can be taken out again" wait_for 20 adapter_gone
