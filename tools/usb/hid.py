"""Keyboards, mice, remotes with a stick of their own, security keys: everything that speaks HID."""
import asyncio
from wire import Device, descriptor, endpoint, interface, word


def item(tag, value=None):
    """One item of a report descriptor (HID 1.11, 6.2.2.2). The size of the value is in the lowest bits."""
    if value is None:
        return bytes([tag])
    size = 1 if value < 0x100 else 2
    return bytes([tag | size]) + value.to_bytes(size, "little")


PAGE, USAGE, LOWEST, HIGHEST, SIZE, COUNT, REPORT = 0x04, 0x08, 0x14, 0x24, 0x74, 0x94, 0x84
FIRST, LAST, INPUT, OUTPUT, FEATURE, OPEN, CLOSE = 0x18, 0x28, 0x80, 0x90, 0xB0, 0xA0, 0xC0


def items(*pairs):
    return b"".join(item(*p) if isinstance(p, tuple) else item(p) for p in pairs)


def hid_interface(number, report_descriptor, address, size=64, interval=10, out=None, kind=(3, 0, 0)):
    return (interface(number, 0, 2 if out else 1, *kind)
            + descriptor(0x21, word(0x0111), 0, 1, 0x22, word(len(report_descriptor)))
            + endpoint(address, 3, size, interval) + (endpoint(out, 3, size, interval) if out else b""))


class Hid(Device):
    reports = {}  # interface number -> its report descriptor

    def feature(self, at, number):
        return None

    def was_told(self, at, number, data):
        """A report from the machine: lights, rumbling."""

    def describe(self, kind, index, language, at):
        if kind == 0x22 and at in self.reports:
            return self.reports[at]
        return super().describe(kind, index, language, at)

    async def asked(self, kind, request, value, index, length, data):
        if kind == 0xA1 and request == 1:
            return self.feature(index & 0xFF, value & 0xFF)
        if kind == 0x21 and request == 9:
            self.was_told(index & 0xFF, value & 0xFF, data)
            return b""
        if kind == 0x21 and request in (10, 11):  # how often to repeat, which language of the two
            return b""
        return None


KEYS = items((PAGE, 1), (USAGE, 6), (OPEN, 1), (REPORT, 1), (PAGE, 7), (FIRST, 0xE0), (LAST, 0xE7), (LOWEST, 0), (HIGHEST, 1),
             (SIZE, 1), (COUNT, 8), (INPUT, 2), (SIZE, 8), (COUNT, 6), (LOWEST, 0), (HIGHEST, 0xE7), (FIRST, 0), (LAST, 0xE7), (INPUT, 0),
             (PAGE, 8), (FIRST, 1), (LAST, 5), (LOWEST, 0), (HIGHEST, 1), (SIZE, 1), (COUNT, 5), (OUTPUT, 2), (SIZE, 3), (COUNT, 1), (OUTPUT, 1), CLOSE)
MEDIA = items((PAGE, 12), (USAGE, 1), (OPEN, 1), (REPORT, 2), (FIRST, 0), (LAST, 0x3FF), (LOWEST, 0), (HIGHEST, 0x3FF), (SIZE, 16), (COUNT, 1), (INPUT, 0), CLOSE)
# -127 to 127, as signed bytes.
MOVES = items((PAGE, 1), (USAGE, 2), (OPEN, 1), (REPORT, 3), (USAGE, 1), (OPEN, 0), (PAGE, 9), (FIRST, 1), (LAST, 3), (LOWEST, 0), (HIGHEST, 1),
              (SIZE, 1), (COUNT, 3), (INPUT, 2), (SIZE, 5), (COUNT, 1), (INPUT, 1), (PAGE, 1), (USAGE, 0x30), (USAGE, 0x31), (USAGE, 0x38),
              (LOWEST, 0x81), (HIGHEST, 0x7F), (SIZE, 8), (COUNT, 3), (INPUT, 6), CLOSE, CLOSE)


class Keyboard(Hid):
    """An ordinary keyboard, with keys for volume and playing."""
    vendor, product = 0x1209, 0xC101
    strings = ("Crumpet", "Pretend Keyboard", "")
    CODES = {**{chr(97 + n): (1, 4 + n) for n in range(26)}, **{str((n + 1) % 10): (1, 0x1E + n) for n in range(10)},
             "ok": (1, 0x28), "esc": (1, 0x29), "backspace": (1, 0x2A), "tab": (1, 0x2B), "space": (1, 0x2C),
             "right": (1, 0x4F), "left": (1, 0x50), "down": (1, 0x51), "up": (1, 0x52), "menu": (1, 0x65), "home": (1, "super"),
             "louder": (2, 0xE9), "quieter": (2, 0xEA), "mute": (2, 0xE2), "play": (2, 0xCD)}
    BUTTONS = tuple(CODES)
    reports = {0: KEYS + MEDIA}
    configuration = hid_interface(0, reports[0], 0x81, 16)

    def was_told(self, at, number, data):
        self.did.add("lights")

    def down(self, report, code):
        if report == 2:
            self.say(0x81, bytes([2]) + word(code))
        elif code == "super":
            self.say(0x81, bytes([1, 8]) + bytes(6))
        else:
            self.say(0x81, bytes([1, 0, code]) + bytes(5))

    def up(self, report):
        self.say(0x81, bytes([report]) + bytes(7 if report == 1 else 2))

    async def press(self, what, seconds):
        if what not in self.CODES:
            raise ValueError(f"it has no {what}")
        report, code = self.CODES[what]
        self.down(report, code)
        await asyncio.sleep(seconds)
        self.up(report)


class MacroPad(Keyboard):
    """A few keys to give a meaning to: F13 to F24, which no ordinary keyboard has."""
    product = 0xC105
    strings = ("Crumpet", "Pretend Macro Pad", "")
    CODES = {f"f{n}": (1, 0x68 + n - 13) for n in range(13, 25)}
    BUTTONS = tuple(CODES)


class AirRemote(Keyboard):
    """A small remote with a stick in the TV's port, as sold for TV boxes: keys, media keys and a mouse in one."""
    product = 0xC102
    strings = ("Crumpet", "Pretend 2.4G Air Remote", "")
    CODES = {k: v for k, v in Keyboard.CODES.items() if k in ("up", "down", "left", "right", "ok", "louder", "quieter", "mute", "play")} | {
        "home": (2, 0x223), "back": (2, 0x224), "menu": (1, 0x65)}
    BUTTONS = (*CODES, "point-left", "point-right", "point-up", "point-down", "click")
    reports = {0: KEYS + MEDIA + MOVES}
    configuration = hid_interface(0, reports[0], 0x81, 16)
    POINTS = {"point-left": (-20, 0), "point-right": (20, 0), "point-up": (0, -20), "point-down": (0, 20)}

    async def press(self, what, seconds):
        if what == "click":
            self.say(0x81, bytes([3, 1, 0, 0, 0]))
            await asyncio.sleep(seconds)
            self.say(0x81, bytes([3, 0, 0, 0, 0]))
        elif what in self.POINTS:
            x, y = self.POINTS[what]
            for _ in range(5):
                self.say(0x81, bytes([3, 0, x & 255, y & 255, 0]))
                await asyncio.sleep(0.02)
        else:
            await super().press(what, seconds)


class Mouse(AirRemote):
    """A mouse."""
    product = 0xC103
    strings = ("Crumpet", "Pretend Mouse", "")
    CODES = {}
    BUTTONS = ("point-left", "point-right", "point-up", "point-down", "click")
    reports = {0: MOVES}
    configuration = hid_interface(0, MOVES, 0x81, 8)


class SecurityKey(Hid):
    """A key for signing in to websites (FIDO). It is there and may be used, but signs nothing."""
    vendor, product = 0x1209, 0xC104
    strings = ("Crumpet", "Pretend Security Key", "")
    reports = {0: items((PAGE, 0xF1D0), (USAGE, 1), (OPEN, 1), (USAGE, 0x20), (LOWEST, 0), (HIGHEST, 0xFF), (SIZE, 8), (COUNT, 64), (INPUT, 2),
                        (USAGE, 0x21), (LOWEST, 0), (HIGHEST, 0xFF), (SIZE, 8), (COUNT, 64), (OUTPUT, 2), CLOSE)}
    configuration = hid_interface(0, reports[0], 0x81, out=0x01, interval=5)

    def interrupt_out(self, address, data):
        # CTAPHID_INIT: the number of this conversation, then what the key can do.
        if data[4:5] == b"\x86":
            self.did.add("asked")
            self.say(0x81, (data[:4] + b"\x86\0\x11" + data[7:15] + b"\1\2\3\4" + bytes([2, 1, 0, 0, 8])).ljust(64, b"\0"))
