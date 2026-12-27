"""Game controllers. Each speaks the way of its maker, as far as Linux's drivers listen: what they ask
is answered, and nothing comes from a controller that wants to be woken before it was."""
import asyncio, os, struct
from hid import CLOSE, COUNT, FEATURE, FIRST, HIGHEST, INPUT, LAST, LOWEST, OPEN, OUTPUT, PAGE, REPORT, SIZE, USAGE, Hid, hid_interface, items
from sound import Sound, sound_card
from wire import Device, descriptor, endpoint, interface, word

STICKS = {"stick-up": (0, -1), "stick-down": (0, 1), "stick-left": (-1, 0), "stick-right": (1, 0)}
CROSS = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}


class Pad(Device):
    """What is held right now. A controller tells it in its own way, in report()."""
    NAMES = ()  # as they are printed on this one

    def __init__(self):
        super().__init__()
        self.held = set()

    def __init_subclass__(cls):
        cls.BUTTONS = (*CROSS, *STICKS, *cls.NAMES)

    def leans(self, names):
        """Which way the cross or the stick points: -1, 0 or 1 across and down."""
        return tuple(sum(names[h][i] for h in self.held if h in names) for i in (0, 1))

    def bits(self, *names):
        """A number with a bit for each name that is held, the first name in the lowest."""
        return sum(1 << i for i, name in enumerate(names) if name and name in self.held)

    def report(self):
        raise NotImplementedError

    def tell(self):
        self.say(0x81, self.report())

    async def press(self, what, seconds):
        if what not in self.BUTTONS:
            raise ValueError(f"it has no {what}")
        self.held.add(what)
        self.tell()
        await asyncio.sleep(seconds)
        self.held.discard(what)
        self.tell()


class Xbox360(Pad):
    """An Xbox 360 controller with a cable."""
    vendor, product, version, kind = 0x045E, 0x028E, 0x0114, (0xFF, 0xFF, 0xFF)
    strings = ("Microsoft Corporation", "Controller", "0000001")
    NAMES = ("a", "b", "x", "y", "lb", "rb", "lt", "rt", "back", "start", "guide", "l3", "r3")
    configuration = (interface(0, 0, 2, 0xFF, 0x5D, 1) + descriptor(0x21, word(0x0110), 1, 0x25, 0x81, 0x14, 0, 0, 0, 0, 0x13, 1, 8, 0, 0)
                     + endpoint(0x81, 3, 32, 4) + endpoint(0x01, 3, 32, 8))

    def report(self):
        x, y = self.leans(STICKS)
        return struct.pack("<BBBBBBhhhh6x", 0, 20, self.bits("up", "down", "left", "right", "start", "back", "l3", "r3"),
                           self.bits("lb", "rb", "guide", "", "a", "b", "x", "y"), 255 * ("lt" in self.held), 255 * ("rt" in self.held),
                           32767 * x, -32767 * y, 0, 0)

    def interrupt_out(self, address, data):
        self.did.add("rumbled" if data[:1] == b"\0" and any(data[3:5]) else "lights")


class EightBitDo(Xbox360):
    """An 8BitDo controller by way of its small radio stick, which speaks as an Xbox 360 controller does."""
    vendor, product = 0x2DC8, 0x3106
    strings = ("8BitDo", "8BitDo Ultimate Wireless Controller", "0000002")


class XboxSeries(Pad):
    """The controller of the Xbox Series, with a cable. It says nothing until it was switched on, and
    repeats that its Xbox button is down until somebody confirms having heard that."""
    vendor, product, version, kind = 0x045E, 0x0B12, 0x0507, (0xFF, 0x47, 0xD0)
    strings = ("Microsoft", "Xbox Wireless Controller", "0000003")
    NAMES = ("a", "b", "x", "y", "lb", "rb", "lt", "rt", "view", "menu", "guide", "share", "l3", "r3")
    configuration = interface(0, 0, 2, 0xFF, 0x47, 0xD0) + endpoint(0x02, 3, 64, 4) + endpoint(0x82, 3, 64, 4)

    def __init__(self):
        super().__init__()
        self.number, self.on = 0, False

    def message(self, command, options, body):
        self.number = self.number % 255 + 1
        return bytes([command, options, self.number, len(body)]) + body

    def listens(self, address):
        if not self.on:  # who it is
            self.say(0x82, self.message(0x02, 0x20, bytes(28)))

    def interrupt_out(self, address, data):
        if data[0] == 5 and data[4] == 0:
            self.on = True
            self.did.add("on")
        elif data[0] == 1:
            self.did.add("confirmed")
        elif data[0] == 9 and any(data[8:10]):
            self.did.add("rumbled")

    def report(self):
        x, y = self.leans(STICKS)
        body = struct.pack("<BBHHhhhh", self.bits("", "", "menu", "view", "a", "b", "x", "y"), self.bits("up", "down", "left", "right", "lb", "rb", "l3", "r3"),
                           1023 * ("lt" in self.held), 1023 * ("rt" in self.held), 32767 * x, -32767 * y, 0, 0).ljust(44, b"\0")
        # The button for sharing is told 26 before the end.
        return self.message(0x20, 0, body[:18] + bytes(["share" in self.held]) + body[19:])

    def tell(self):
        if self.on:
            self.say(0x82, self.report())

    async def press(self, what, seconds):
        if what != "guide":
            return await super().press(what, seconds)
        if self.on:
            for down in (1, 0):
                self.did.discard("confirmed")
                for _ in range(10):
                    self.say(0x82, self.message(7, 0x30, bytes([down, 0x5B])))
                    await asyncio.sleep(max(seconds, 0.05) if down else 0.05)
                    if "confirmed" in self.did:
                        break


class XboxElite(XboxSeries):
    """The Xbox Elite controller (Series 2), with a cable. Its paddles are left out."""
    product = 0x0B00
    strings = ("Microsoft", "Xbox Elite Wireless Controller Series 2", "0000004")
    NAMES = tuple(name for name in XboxSeries.NAMES if name != "share")


def play_report(*features):
    """What a PlayStation controller sends and answers, as sizes. The driver knows what is in it."""
    return items((PAGE, 1), (USAGE, 5), (OPEN, 1), (REPORT, 1), (USAGE, 0x30), (USAGE, 0x31), (USAGE, 0x32), (USAGE, 0x35), (LOWEST, 0), (HIGHEST, 0xFF),
                 (SIZE, 8), (COUNT, 4), (INPUT, 2), (PAGE, 0xFF00), (USAGE, 0x20), (COUNT, 59), (INPUT, 2),
                 *[p for number, size, kind in features for p in ((REPORT, number), (USAGE, 0x20 + number % 64), (COUNT, size), (kind, 2))], CLOSE)


class PlayStation(Pad, Hid):
    """What the PlayStation 4's and 5's have in common. They never stop talking, as they tell how they are held."""
    vendor, product, version = 0x054C, 0x0CE6, 0x0100
    NAMES = ("cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "share", "options", "ps", "touchpad", "l3", "r3")
    AT = 0  # the interface that is the controller
    EIGHTHS = {(0, -1): 0, (1, -1): 1, (1, 0): 2, (1, 1): 3, (0, 1): 4, (-1, 1): 5, (-1, 0): 6, (-1, -1): 7}
    address = bytes.fromhex("0202c0ffee01")
    # Middle, and as far as it goes each way, for three ways to turn it, how fast, and three ways to hold it.
    MEASURED = struct.pack("<17h", 0, 0, 0, 8700, -8700, 8700, -8700, 8700, -8700, 540, 540, 8192, -8192, 8192, -8192, 8192, -8192)

    def stick_and_buttons(self):
        x, y = self.leans(STICKS)
        cross = self.EIGHTHS.get(self.leans(CROSS), 8)
        return (bytes([128 + 127 * x, 128 + 127 * y, 128, 128]),
                bytes([cross | self.bits("square", "cross", "circle", "triangle") << 4,
                       self.bits("l1", "r1", "l2", "r2", "share", "options", "l3", "r3"), self.bits("ps", "touchpad")]))

    async def lives(self):
        self.cable.shorten()
        while True:
            await asyncio.sleep(0.02)
            if 0x81 in self.cable.listening and not self.cable.behind():
                self.tell()

    def interrupt_out(self, address, data):
        self.did.add("lights")


class PlayStation4(PlayStation):
    """The controller of the PlayStation 4 (DualShock 4), with a cable."""
    product = 0x09CC
    strings = ("Sony Interactive Entertainment", "Wireless Controller", "")
    reports = {0: play_report((5, 31, OUTPUT), (2, 36, FEATURE), (0x12, 15, FEATURE), (0xA3, 48, FEATURE))}
    configuration = hid_interface(0, reports[0], 0x81, out=0x03, interval=5)
    address = bytes.fromhex("0402c0ffee01")

    def feature(self, at, number):
        return {2: bytes([2]) + self.MEASURED + bytes(2), 0x12: bytes([0x12]) + self.address + bytes(9), 0xA3: bytes([0xA3]) + bytes(48)}.get(number)

    def report(self):
        sticks, buttons = self.stick_and_buttons()
        # Half full, with a cable. Nobody touches the pad.
        body = sticks + buttons + bytes([255 * ("l2" in self.held), 255 * ("r2" in self.held)]) + os.urandom(1) + bytes(7) + word(0) + word(8192) + word(0) + bytes(5) + bytes([0x15, 0, 0])
        return (b"\1" + body + b"\1" + (b"\0" + bytes([0x80, 0, 0, 0]) * 2) * 3).ljust(64, b"\0")


class PlayStation5(Sound, PlayStation):
    """The controller of the PlayStation 5 (DualSense), with a cable. It is a sound card as well, with a
    speaker and a microphone, so the TV must not send its sound there."""
    strings = ("Sony Interactive Entertainment", "DualSense Wireless Controller", "")
    AT, MICROPHONES = 3, 2
    reports = {3: play_report((2, 47, OUTPUT), (5, 40, FEATURE), (9, 19, FEATURE), (0x20, 63, FEATURE))}
    configuration = sound_card(0, 4, 2, out=0x01, into=0x82, terminal=(0x0301, 0x0402)) + hid_interface(3, reports[3], 0x81, out=0x03, interval=6)

    def feature(self, at, number):
        about = bytearray(64)
        about[0], about[24:28], about[28:32], about[44:46] = 0x20, struct.pack("<I", 0x0413), struct.pack("<I", 0x0110002A), word(0x0444)
        return {5: bytes([5]) + self.MEASURED + bytes(6), 9: bytes([9]) + self.address + bytes(13), 0x20: bytes(about)}.get(number)

    async def asked(self, kind, request, value, index, length, data):
        if index & 0xFF == self.AT and kind in (0x21, 0xA1):
            return await Hid.asked(self, kind, request, value, index, length, data)
        return self.sound_asked(kind, request, value, index, data)

    def report(self):
        sticks, buttons = self.stick_and_buttons()
        body = (sticks + bytes([255 * ("l2" in self.held), 255 * ("r2" in self.held), 0]) + buttons + bytes(5) + word(0) + os.urandom(1) + bytes(3)
                + word(0) + word(8192) + word(0) + bytes(5) + bytes([0x80, 0, 0, 0]) * 2 + bytes(12) + bytes([0x15, 0, 0]))
        return (b"\1" + body).ljust(64, b"\0")


class PlayStation5Edge(PlayStation5):
    """Sony's dearer controller for the PlayStation 5 (DualSense Edge), with a cable. Its paddles are left out."""
    product = 0x0DF2
    strings = ("Sony Interactive Entertainment", "DualSense Edge Wireless Controller", "")


class SwitchPro(Pad, Hid):
    """Nintendo's Switch Pro Controller, with a cable. Linux has to greet it, read from its memory how far
    its sticks go, and ask for its long reports, or it keeps silent."""
    vendor, product, version = 0x057E, 0x2009, 0x0200
    strings = ("Nintendo Co., Ltd.", "Pro Controller", "000000000001")
    NAMES = ("a", "b", "x", "y", "l", "r", "zl", "zr", "minus", "plus", "home", "capture", "l3", "r3")
    reports = {0: items((PAGE, 1), (USAGE, 4), (OPEN, 1), (PAGE, 0xFF00), (LOWEST, 0), (HIGHEST, 0xFF), (SIZE, 8), (COUNT, 63),
                        *[p for number in (0x30, 0x21, 0x81) for p in ((REPORT, number), (USAGE, 1), (INPUT, 3))],
                        *[p for number in (0x01, 0x10, 0x80, 0x82) for p in ((REPORT, number), (USAGE, 2), (OUTPUT, 0x83))], CLOSE)}
    configuration = hid_interface(0, reports[0], 0x81, out=0x01, interval=8)
    ADDRESS = bytes.fromhex("0602c0ffee01")

    def __init__(self):
        super().__init__()
        self.time, self.talks = 0, False
        self.memory = bytearray(b"\xff" * 0x10000)
        far, middle = self.pair(1500, 1500), self.pair(2048, 2048)
        self.memory[0x603D:0x604F] = far + middle + far + middle + far + far  # left and right stick
        self.memory[0x6020:0x6038] = struct.pack("<12h", 0, 0, 0, 16384, 16384, 16384, 0, 0, 0, 13371, 13371, 13371)

    @staticmethod
    def pair(x, y):
        return (x | y << 12).to_bytes(3, "little")

    def head(self, number):
        self.time = (self.time + 1) % 256
        x, y = self.leans(STICKS)
        return (bytes([number, self.time, 0x91, self.bits("y", "x", "b", "a", "", "", "r", "zr"), self.bits("minus", "plus", "r3", "l3", "home", "capture"),
                       self.bits("down", "up", "right", "left", "", "", "l", "zl")]) + self.pair(2048 + 1500 * x, 2048 - 1500 * y) + self.pair(2048, 2048) + b"\0")

    def report(self):
        return (self.head(0x30) + struct.pack("<6h", 0, 0, 4096, 0, 0, 0) * 3).ljust(64, b"\0")

    async def lives(self):
        self.cable.shorten()
        while True:
            await asyncio.sleep(0.015)
            if self.talks and 0x81 in self.cable.listening and not self.cable.behind():
                self.tell()

    def tell(self):
        if self.talks:
            super().tell()

    def interrupt_out(self, address, data):
        if data[0] == 0x80:
            if data[1] in (1, 2, 3):
                self.say(0x81, (bytes([0x81, data[1]]) + (b"\0\3" + self.ADDRESS if data[1] == 1 else b"")).ljust(64, b"\0"))
        elif data[0] == 0x01 and len(data) > 10:
            asked, more, answer = data[10], data[11:], b""
            if asked == 0x02:
                answer = bytes([4, 0x21, 3, 2]) + self.ADDRESS + bytes([1, 1])
            elif asked == 0x03:
                self.talks = more[0] == 0x30
            elif asked == 0x10:
                at, size = int.from_bytes(more[:4], "little"), more[4]
                answer = more[:5] + bytes(self.memory[at:at + size])
            elif asked == 0x30:
                self.did.add("lights")
            self.say(0x81, (self.head(0x21) + bytes([0x90 if answer else 0x80, asked]) + answer).ljust(64, b"\0"))


class PlainPad(Pad, Hid):
    """A cheap controller of no known maker, which only follows the standard."""
    vendor, product = 0x1209, 0xC301
    strings = ("", "USB Gamepad", "")
    NAMES = tuple(str(n) for n in range(1, 13))
    WHAT = 5  # a game pad

    def __init_subclass__(cls, what=None):
        super().__init_subclass__()
        if what:
            cls.reports, cls.configuration = cls.made(what)

    @staticmethod
    def made(what):
        report = items((PAGE, 1), (USAGE, what), (OPEN, 1), (USAGE, 0x30), (USAGE, 0x31), (USAGE, 0x32), (USAGE, 0x35), (LOWEST, 0), (HIGHEST, 0xFF),
                       (SIZE, 8), (COUNT, 4), (INPUT, 2), (USAGE, 0x39), (LOWEST, 0), (HIGHEST, 7), (SIZE, 4), (COUNT, 1), (INPUT, 0x42),
                       (PAGE, 9), (FIRST, 1), (LAST, 12), (HIGHEST, 1), (SIZE, 1), (COUNT, 12), (INPUT, 2), CLOSE)
        return {0: report}, hid_interface(0, report, 0x81, 8)

    def report(self):
        x, y = self.leans(STICKS)
        cross = PlayStation.EIGHTHS.get(self.leans(CROSS), 15)
        return bytes([128 + 127 * x, 128 + 127 * y, 128, 128]) + word(cross | self.bits(*self.NAMES) << 4)


class CheapPad(PlainPad, what=5):
    """A cheap controller of no known maker, which only follows the standard."""


class OldJoystick(PlainPad, what=4):
    """The same, but it calls itself a joystick, as many cheap and old ones do."""
    product = 0xC302
    strings = ("", "USB Joystick", "")
