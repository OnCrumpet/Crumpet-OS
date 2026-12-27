"""A webcam, a printer, a piano, a network adapter, a Bluetooth stick, and devices that are broken."""
import asyncio, struct
from hid import Hid, hid_interface, items, KEYS
from pads import CheapPad
from sound import Sound, association, sound_card
from wire import HIGH, Device, descriptor, endpoint, interface, word


class Webcam(Sound, Device):
    """A webcam with a microphone. Its picture is a bar that moves over grey."""
    vendor, product, speed, kind = 0x1209, 0xC401, HIGH, (0xEF, 2, 1)
    strings = ("Crumpet", "Pretend Webcam", "0005")
    WIDE, HIGH_, MICROPHONES = 320, 240, 1
    FRAME, PART = WIDE * HIGH_ * 2, 16384
    YUY2 = bytes.fromhex("5955593200001000800000aa00389b71")
    _control = descriptor(0x24, 1, word(0x0100), word(13 + 17 + 9), struct.pack("<I", 48000000), 1, 1) + descriptor(0x24, 2, 1, word(0x0201), 0, 0, word(0), word(0), word(0), 2, word(0)) + descriptor(0x24, 3, 2, word(0x0101), 0, 1, 0)
    _picture = (descriptor(0x24, 4, 1, 1, YUY2, 16, 1, 0, 0, 0, 0)
                + descriptor(0x24, 5, 1, 0, word(WIDE), word(HIGH_), struct.pack("<IIIIB", FRAME * 80, FRAME * 80, FRAME, 1000000, 1), struct.pack("<I", 1000000)))
    configuration = (association(0, 2, 0x0E, 3, 0) + interface(0, 0, 0, 0x0E, 1, 0) + _control
                     + interface(1, 0, 1, 0x0E, 2, 0) + descriptor(0x24, 1, 1, word(14 + len(_picture)), 0x81, 0, 2, 0, 0, 0, 1, 0) + _picture + endpoint(0x81, 2, 512, 0)
                     + association(2, 2, 1, 0, 0) + sound_card(2, 0, 1, into=0x84, interval=4))

    def __init__(self):
        super().__init__()
        self.at, self.frame, self.line = 0, 0, 0
        self.shown = self.draw()
        self.settled = struct.pack("<HBBIHHHHHII", 0, 1, 1, 1000000, 0, 0, 0, 0, 0, self.FRAME, self.PART)

    def draw(self):
        bar = self.frame * 16 % self.WIDE
        row = b"".join(bytes([235 if bar <= x < bar + 32 else 90, 128]) for x in range(self.WIDE))
        return row * self.HIGH_

    async def asked(self, kind, request, value, index, length, data):
        if index & 0xFF == 1 and value >> 8 in (1, 2):  # trying a picture size, and settling on it
            if kind == 0x21:
                self.at = 0
                return b""
            return {0x86: b"\3", 0x85: word(26)}.get(request, self.settled)
        return self.sound_asked(kind, request, value, index, data)

    async def bulk_in(self, address, length):
        if self.at == 0:
            await asyncio.sleep(0.1)
            self.frame += 1
            self.shown = self.draw()
            self.did.add("filmed")
        part = self.shown[self.at:self.at + min(length, self.PART) - 2]
        self.at += len(part)
        last = self.at >= self.FRAME
        if last:
            self.at = 0
        return bytes([2, 0x80 | 2 * last | self.frame & 1]) + part


class Printer(Device):
    """A printer that takes everything and keeps nothing."""
    vendor, product, speed = 0x1209, 0xC402, HIGH
    strings = ("Crumpet", "Pretend Printer", "0006")
    configuration = interface(0, 0, 2, 7, 1, 2) + endpoint(0x01, 2, 512, 0) + endpoint(0x82, 2, 512, 0)

    async def asked(self, kind, request, value, index, length, data):
        if request == 0:
            text = b"MFG:Crumpet;MDL:Pretend Printer;CLS:PRINTER;CMD:PCL,PJL;"
            return struct.pack(">H", len(text) + 2) + text
        return {1: b"\x18", 2: b""}.get(request)  # paper there, no error

    async def bulk_out(self, address, data):
        self.did.add("printed")
        return True


class Piano(Device):
    """A keyboard for music (MIDI)."""
    vendor, product = 0x1209, 0xC403
    strings = ("Crumpet", "Pretend Piano", "0007")
    BUTTONS = ("c", "e", "g")
    _jacks = descriptor(0x24, 2, 1, 1, 0) + descriptor(0x24, 2, 2, 2, 0) + descriptor(0x24, 3, 1, 3, 1, 2, 1, 0) + descriptor(0x24, 3, 2, 4, 1, 1, 1, 0)
    configuration = (interface(0, 0, 0, 1, 1, 0) + descriptor(0x24, 1, word(0x0100), word(9), 1, 1) + interface(1, 0, 2, 1, 3, 0)
                     + descriptor(0x24, 1, word(0x0100), word(7 + len(_jacks) + 9 + 5 + 9 + 5)) + _jacks
                     + endpoint(0x01, 2, 64, 0, 0, 0) + descriptor(0x25, 1, 1, 1) + endpoint(0x81, 2, 64, 0, 0, 0) + descriptor(0x25, 1, 1, 3))

    def __init__(self):
        super().__init__()
        self.notes = asyncio.Queue()

    async def bulk_in(self, address, length):
        return await self.notes.get()

    async def press(self, what, seconds):
        if what not in self.BUTTONS:
            raise ValueError(f"it has no {what}")
        note = {"c": 60, "e": 64, "g": 67}[what]
        self.notes.put_nowait(bytes([0x09, 0x90, note, 100]))
        await asyncio.sleep(seconds)
        self.notes.put_nowait(bytes([0x08, 0x80, note, 0]))


class Network(Device):
    """A network adapter with the cable in, and a small home network behind it: a router at 10.77.0.1 that gives
    the TV 10.77.0.2 and answers when it is asked whether it is there. It leads nowhere else."""
    vendor, product, speed, kind = 0x1209, 0xC404, HIGH, (2, 0, 0)
    strings = ("Crumpet", "Pretend Network Adapter", "0008")
    other = {4: "0277C0FFEE01"}
    configuration = (interface(0, 0, 1, 2, 6, 0) + descriptor(0x24, 0, word(0x0110)) + descriptor(0x24, 6, 0, 1)
                     + descriptor(0x24, 0x0F, 4, struct.pack("<IHHB", 0, 1514, 0, 0)) + endpoint(0x83, 3, 16, 6)
                     + interface(1, 0, 0, 0x0A, 0, 0) + interface(1, 1, 2, 0x0A, 0, 0) + endpoint(0x81, 2, 512, 0) + endpoint(0x02, 2, 512, 0))
    HERE, THERE, MINE = bytes([10, 77, 0, 1]), bytes([10, 77, 0, 2]), bytes.fromhex("0277c0ffee02")

    def __init__(self):
        super().__init__()
        self.coming, self.part = asyncio.Queue(), b""

    def listens(self, address):
        self.say(0x83, struct.pack("<BBHHHII", 0xA1, 0x2A, 0, 0, 8, 10 ** 9, 10 ** 9))  # how fast
        self.say(0x83, struct.pack("<BBHHH", 0xA1, 0, 1, 0, 0))  # the cable is in

    async def asked(self, kind, request, value, index, length, data):
        return b"" if kind == 0x21 else None

    async def bulk_in(self, address, length):
        return await self.coming.get()

    async def bulk_out(self, address, data):
        self.part += data
        if len(data) % 512 or not data:
            frame, self.part = self.part, b""
            if len(frame) >= 14 and (answer := self.answer(frame)):
                self.coming.put_nowait((frame[6:12] + self.MINE + frame[12:14] + answer).ljust(60, b"\0"))
        return True

    @staticmethod
    def sum(data):
        total = sum(struct.unpack(f">{len(data) // 2}H", data)) if len(data) % 2 == 0 else Network.sum(data + b"\0") ^ 0xFFFF
        while total >> 16:
            total = (total & 0xFFFF) + (total >> 16)
        return total ^ 0xFFFF

    def packet(self, protocol, to, body):
        head = struct.pack(">BBHHHBBH", 0x45, 0, 20 + len(body), 0, 0, 64, protocol, 0) + self.HERE + to
        return head[:10] + struct.pack(">H", self.sum(head)) + head[12:] + body

    def answer(self, frame):
        kind, body = frame[12:14], frame[14:]
        if kind == b"\x08\x06" and body[6:8] == b"\0\1" and body[24:28] == self.HERE:  # Who has this address?
            return body[:6] + b"\0\2" + self.MINE + self.HERE + body[8:18]
        if kind != b"\x08\x00":
            return None
        inside = body[(body[0] & 15) * 4:int.from_bytes(body[2:4], "big")]
        if body[9] == 1 and inside[0] == 8 and body[16:20] == self.HERE:  # Are you there?
            self.did.add("reached")
            answer = b"\0\0\0\0" + inside[4:]
            return self.packet(1, body[12:16], answer[:2] + struct.pack(">H", self.sum(answer)) + answer[4:])
        if body[9] == 17 and inside[2:4] == b"\0\x43":  # May I have an address?
            asked, options, at = inside[8:], {}, 240
            while at + 1 < len(asked) and asked[at] != 255:
                options[asked[at]] = asked[at + 2:at + 2 + asked[at + 1]]
                at += 2 + asked[at + 1]
            says = {1: 2, 3: 5}.get(options.get(53, b"\0")[0])
            if not says:
                return None
            self.did.add("connected") if says == 5 else None
            told = (bytes([53, 1, says, 54, 4]) + self.HERE + bytes([51, 4, 0, 0, 14, 16, 1, 4, 255, 255, 255, 0, 3, 4]) + self.HERE + b"\xff")
            reply = (b"\2" + asked[1:16] + self.THERE + self.HERE + bytes(4) + asked[28:44] + bytes(192) + asked[236:240] + told).ljust(300, b"\0")
            return self.packet(17, b"\xff" * 4, struct.pack(">HHHH", 67, 68, 8 + len(reply), 0) + reply)
        return None


class Bluetooth(Device):
    """A Bluetooth stick. It has no radio: it says yes to everything, and finds nobody."""
    vendor, product, kind = 0x1209, 0xC405, (0xE0, 1, 1)
    strings = ("Crumpet", "Pretend Bluetooth Stick", "")
    configuration = (interface(0, 0, 3, 0xE0, 1, 1) + endpoint(0x81, 3, 16, 1) + endpoint(0x02, 2, 64, 0) + endpoint(0x82, 2, 64, 0)
                     + interface(1, 0, 2, 0xE0, 1, 1) + endpoint(0x03, 1, 0, 1) + endpoint(0x83, 1, 0, 1))
    # Answers that have to make sense, by the number of what was asked.
    NUMBERS = {
        0x1001: struct.pack("<BHBHH", 9, 0, 9, 0x5F1, 0),  # version 5.0
        0x1003: bytes.fromhex("ffff8ffedbff5b87"),  # what it can do
        0x1004: bytes([0, 2]) + bytes.fromhex("ffff8ffedbff5b87"),
        0x1005: struct.pack("<HBHH", 1021, 64, 8, 1),  # room for what is sent
        0x1009: bytes.fromhex("1122334455c1"),  # its address
        0x2002: struct.pack("<HB", 251, 8),
        0x2003: bytes([1]) + bytes(7),
    }

    # How much comes back for the others that Linux asks. Everything else is only confirmed.
    SIZES = {0x0C14: 248, 0x0C16: 2, 0x0C19: 1, 0x0C1B: 4, 0x0C23: 3, 0x0C25: 2, 0x0C38: 1, 0x0C39: 1, 0x0C46: 1, 0x0C47: 1, 0x0C58: 1, 0x1002: 64,
             0x200F: 1, 0x201C: 8, 0x2023: 4, 0x202A: 1, 0x202F: 8, 0x203A: 2, 0x203B: 1, 0x204A: 1, 0x204B: 2}

    async def asked(self, kind, request, value, index, length, data):
        if kind != 0x20 or len(data) < 3:
            return None
        asked = struct.unpack("<H", data[:2])[0]
        # A search ends at once: 0x0401 is acknowledged, and then it is over.
        if asked == 0x0401:
            self.did.add("searched")
            events = [bytes([0x0F, 4, 0, 1]) + data[:2], bytes([0x01, 1, 0])]
        else:
            said = b"\0" + self.NUMBERS.get(asked, bytes(self.SIZES.get(asked, 0)))
            events = [bytes([0x0E, 3 + len(said), 1]) + data[:2] + said]
        for event in events:
            for at in range(0, len(event), 16):
                self.say_all(event[at:at + 16])
            if len(event) % 16 == 0:
                self.say_all(b"")
        return b""

    def say_all(self, data):
        self.say(0x81, data)


class Mute(Device):
    """Broken: it is there, but never answers."""
    configuration = hid_interface(0, KEYS, 0x81)

    async def control(self, kind, request, value, index, length, data):
        self.did.add("asked")
        await asyncio.Event().wait()


class Liar(Hid):
    """Broken: it says that its description is longer than it is, and what comes is torn off in the middle."""
    vendor, product = 0x1209, 0xC501
    strings = ("Crumpet", "Pretend Liar", "")
    configuration = hid_interface(0, KEYS, 0x81)

    def configuration_descriptor(self):
        whole = super().configuration_descriptor()
        self.did.add("asked")
        return whole[:2] + word(4000) + whole[4:20] + b"\xff\x04\x00"

    def describe(self, kind, index, language, at):
        return items((0xFC, 0xFFFF)) * 3 if kind == 0x22 else super().describe(kind, index, language, at)


class OddName(CheapPad):
    """A controller whose name is long and full of signs that mean something to programs."""
    product = 0xC502
    strings = ("", "<h1><img src='file:///etc/passwd'>50% \"off\"</h1> $(reboot) \\n &amp; %1 " + "W" * 40, "")
    configuration, reports = CheapPad.configuration, CheapPad.reports
