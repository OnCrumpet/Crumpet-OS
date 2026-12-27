"""What holds files: sticks and disks, a card reader, a phone and a camera."""
import asyncio, os, struct
from wire import HIGH, Device, descriptor, endpoint, interface, word

BLOCK = 512


class Disk(Device):
    """A stick or disk that keeps what is written in a file out here. Without a file it is an empty card reader."""
    vendor, product, speed = 0x1209, 0xC601, HIGH
    strings = ("Crumpet", "Pretend Stick", "C0FFEE000001")
    configuration = interface(0, 0, 2, 8, 6, 0x50) + endpoint(0x81, 2, 512, 0) + endpoint(0x02, 2, 512, 0)
    REMOVABLE, PROTECTED, SLOTS = True, False, 1

    def __init__(self, path=None):
        super().__init__()
        self.path = path
        self.file = open(path, "rb" if self.PROTECTED else "r+b", buffering=0) if path else None
        self.blocks = os.path.getsize(path) // BLOCK if path else 0
        self.answers, self.left, self.sense = asyncio.Queue(), b"", (0, 0, 0)
        self.wanted = None  # what the machine is about to send: from where, to where, for which command, whether to keep it

    async def asked(self, kind, request, value, index, length, data):
        if kind == 0xA1 and request == 0xFE:
            return bytes([self.SLOTS - 1])
        if kind == 0x21 and request == 0xFF:
            self.answers, self.left, self.wanted = asyncio.Queue(), b"", None
            return b""
        return None

    async def bulk_in(self, address, length):
        # An answer longer than what is fetched at once goes on with the next time.
        self.left = self.left or await self.answers.get()
        part, self.left = self.left[:length], self.left[length:]
        return part

    async def bulk_out(self, address, data):
        if self.wanted:
            at, end, tag, keep = self.wanted
            if keep:
                self.write(at, data)
            at += len(data)
            self.wanted = (at, end, tag, keep) if at < end else None
            if at >= end:
                self.ends(tag, 0 if keep else 1, 0 if keep else end)
            return True
        if len(data) != 31 or data[:4] != b"USBC":
            return False
        tag, size, flags, slot, _ = struct.unpack("<IIBBB", data[4:15])
        self.command(tag, size, bool(flags & 0x80), slot, data[15:31])
        return True

    def ends(self, tag, status, left):
        self.answers.put_nowait(b"USBS" + struct.pack("<IIB", tag, left, status))

    def read(self, at, size):
        self.did.add("read")
        return os.pread(self.file.fileno(), size, at)

    def write(self, at, data):
        self.did.add("written")
        os.pwrite(self.file.fileno(), data, at)

    def command(self, tag, size, inward, slot, c):
        answer, status = b"", 0
        code = c[0]
        needs = code in (0x00, 0x25, 0x28, 0x2A, 0x35, 0x88, 0x8A, 0x9E)

        def no(*sense):
            nonlocal status
            self.sense, status = sense, 1
        if slot >= self.SLOTS:
            no(5, 0x25, 0)
        elif needs and not self.file:
            no(2, 0x3A, 0)  # nothing is in it
        elif code == 0x12:
            if c[1] & 1:
                answer = {0: bytes([0, 0, 0, 2, 0, 0x80]), 0x80: bytes([0, 0x80, 0, 4]) + b"0001"}.get(c[2], b"")
                if not answer:
                    no(5, 0x24, 0)
            else:
                answer = bytes([0, 0x80 * self.REMOVABLE, 6, 2, 31, 0, 0, 0]) + b"Crumpet " + self.strings[1].removeprefix("Pretend ").encode()[:16].ljust(16) + b"1.0 "
        elif code == 0x03:
            answer = bytes([0x70, 0, self.sense[0], 0, 0, 0, 0, 10, 0, 0, 0, 0, self.sense[1], self.sense[2], 0, 0, 0, 0])
            self.sense = (0, 0, 0)
        elif code == 0x25:
            answer = struct.pack(">II", min(self.blocks - 1, 0xFFFFFFFF), BLOCK)
        elif code == 0x9E and c[1] & 31 == 0x10:
            answer = struct.pack(">QI", self.blocks - 1, BLOCK).ljust(32, b"\0")
        elif code in (0x1A, 0x5A):
            answer = bytes([3, 0, 0x80 * self.PROTECTED, 0]) if code == 0x1A else bytes([0, 6, 0, 0x80 * self.PROTECTED, 0, 0, 0, 0])
        elif code in (0x28, 0x88, 0x2A, 0x8A):
            first, count = struct.unpack(">I", c[2:6]) + struct.unpack(">H", c[7:9]) if code in (0x28, 0x2A) else struct.unpack(">QI", c[2:14])
            if first + count > self.blocks:
                no(5, 0x21, 0)
            elif code in (0x28, 0x88):
                answer = self.read(first * BLOCK, count * BLOCK)
                if answer is None:
                    answer = b""
                    no(3, 0x11, 0)  # a spot that can't be read
            elif self.PROTECTED:
                no(7, 0x27, 0)
            elif count:
                self.wanted = (first * BLOCK, (first + count) * BLOCK, tag, True)
                return
        elif code not in (0x00, 0x1B, 0x1E, 0x35, 0x2F):
            no(5, 0x20, 0)
        if size and inward:
            answer = answer[:size]
            # A device that has less than was asked for says so in the count that is left.
            self.answers.put_nowait(answer)
        elif size:  # What was refused comes all the same, and is thrown away.
            self.wanted = (0, size, tag, False)
            return
        self.ends(tag, status, size - len(answer) if inward else 0)


class HardDisk(Disk):
    """A disk in a case. It does not call itself removable."""
    product = 0xC602
    strings = ("Crumpet", "Pretend Disk", "C0FFEE000002")
    REMOVABLE = False


class CardReader(Disk):
    """A reader for memory cards with four slots, all of them empty."""
    product = 0xC603
    strings = ("Crumpet", "Pretend Reader", "C0FFEE000003")
    SLOTS = 4


class Protected(Disk):
    """A stick whose little switch says that nothing may be written."""
    product = 0xC604
    strings = ("Crumpet", "Pretend Locked", "C0FFEE000004")
    PROTECTED = True


class Worn(Disk):
    """A stick that can no longer be read from its 2nd megabyte on."""
    product = 0xC605
    strings = ("Crumpet", "Pretend Worn", "C0FFEE000005")

    def read(self, at, size):
        return super().read(at, size) if at + size <= 1 << 20 else None


def text(words):
    return bytes([len(words) + 1]) + words.encode("utf-16-le") + b"\0\0" if words else b"\0"


def numbers(kind, *many):
    return struct.pack(f"<I{len(many)}{kind}", len(many), *many)


class Camera(Device):
    """A camera that shows its pictures (PTP). A folder "DCIM" with whatever is in the folder it was given."""
    vendor, product, speed = 0x1209, 0xC606, HIGH
    strings = ("Crumpet", "Pretend Camera", "C0FFEE000006")
    configuration = interface(0, 0, 3, 6, 1, 1) + endpoint(0x81, 2, 512, 0) + endpoint(0x02, 2, 512, 0) + endpoint(0x83, 3, 28, 6)
    SAYS = ""
    CODES = (0x1001, 0x1002, 0x1003, 0x1004, 0x1005, 0x1006, 0x1007, 0x1008, 0x1009, 0x100A)
    STORE = 0x00010001

    def __init__(self, path=None):
        super().__init__()
        self.pictures = [os.path.join(path, name) for name in sorted(os.listdir(path))] if path else []
        self.answers, self.left = asyncio.Queue(), b""

    async def bulk_in(self, address, length):
        self.left = self.left or await self.answers.get()
        part, self.left = self.left[:length], self.left[length:]
        return part

    async def asked(self, kind, request, value, index, length, data):
        return {0x67: b"\4\0\1\x20", 0x66: b"", 0x64: b""}.get(request)  # it is well; start again; never mind

    def about(self, number):
        """What there is to know about a file: (its name, size, kind, the folder it is in)."""
        if number == 1:
            return "DCIM", 0, 0x3001, 0
        if 2 <= number < 2 + len(self.pictures):
            path = self.pictures[number - 2]
            return os.path.basename(path), os.path.getsize(path), 0x3801 if path.lower().endswith((".jpg", ".jpeg")) else 0x3000, 1
        return None

    def inside(self, folder):
        everything = [1, *range(2, 2 + len(self.pictures))]
        return everything if folder == 0 else [n for n in everything if self.about(n)[3] == (0 if folder == 0xFFFFFFFF else folder)]

    def told(self, code, asked):
        """(the answer, its data) for what the machine asks."""
        one = asked[0] if asked else 0
        if code == 0x1001:
            return 0x2001, (struct.pack("<HIH", 100, 6, 100) + text(self.SAYS) + word(0) + numbers("H", *self.CODES) + numbers("H") + numbers("H") + numbers("H")
                            + numbers("H", 0x3001, 0x3801) + text(self.strings[0]) + text(self.strings[1]) + text("1.0") + text(self.strings[2]))
        if code in (0x1002, 0x1003):
            return 0x2001, None
        if code == 0x1004:
            return 0x2001, numbers("I", self.STORE)
        if code == 0x1005:
            return 0x2001, struct.pack("<HHHQQI", 3, 2, 0, 32 << 30, 16 << 30, 0xFFFFFFFF) + text("Internal storage") + text("")
        if code in (0x1006, 0x1007):
            found = self.inside(asked[2] if len(asked) > 2 else 0)
            return (0x2001, numbers("I", *found)) if code == 0x1007 else (0x2001, None, len(found))
        if code not in self.CODES:
            return 0x2005, None
        about = self.about(one)
        if not about:
            return 0x2009, None
        name, size, kind, folder = about
        if code == 0x1008:
            return 0x2001, (struct.pack("<IHHIHIIIIIIIHII", self.STORE, kind, 0, size, 0, 0, 0, 0, 0, 0, 0, folder, kind == 0x3001, 0, 0) + text(name) + text("20261224T180000") * 2 + text(""))
        if code == 0x1009 and folder:
            self.did.add("fetched")
            with open(self.pictures[one - 2], "rb") as f:
                return 0x2001, f.read()
        return self.more(code, asked, about)

    def more(self, code, asked, about):
        return 0x2010 if code == 0x100A else 0x2005, None  # no small picture

    async def bulk_out(self, address, data):
        if len(data) < 12:
            return False
        length, kind, code, number = struct.unpack("<IHHI", data[:12])
        if kind != 1:
            return True
        asked = struct.unpack(f"<{(length - 12) // 4}I", data[12:length])
        answer, body, *said = self.told(code, asked)
        if body is not None:
            whole = struct.pack("<IHHI", 12 + len(body), 2, code, number) + body
            self.answers.put_nowait(whole)
            if len(whole) % 512 == 0:
                self.answers.put_nowait(b"")
        self.answers.put_nowait(struct.pack("<IHHI", 12 + 4 * len(said), 3, answer, number) + struct.pack(f"<{len(said)}I", *said))
        return True


class Phone(Camera):
    """An Android phone that was told to share its files (MTP)."""
    vendor, product = 0x18D1, 0x4EE1
    strings = ("Crumpet", "Pretend Phone", "C0FFEE000007")
    configuration = interface(0, 0, 3, 0xFF, 0xFF, 0, name=5) + endpoint(0x81, 2, 512, 0) + endpoint(0x02, 2, 512, 0) + endpoint(0x83, 3, 28, 6)
    other = {5: "MTP", 0xEE: "MSFT100\x01"}
    SAYS = "microsoft.com: 1.0; android.com: 1.0;"
    CODES = (*Camera.CODES[:9], 0x101B, 0x9801, 0x9802, 0x9803, 0x9805)
    PROPERTIES = {0xDC01: 6, 0xDC02: 4, 0xDC03: 4, 0xDC04: 8, 0xDC07: 0xFFFF, 0xDC09: 0xFFFF, 0xDC0B: 6, 0xDC41: 10, 0xDC44: 0xFFFF}

    def value(self, code, number, about):
        name, size, kind, folder = about
        return {0xDC01: struct.pack("<I", self.STORE), 0xDC02: word(kind), 0xDC03: word(0), 0xDC04: struct.pack("<Q", size), 0xDC07: text(name),
                0xDC09: text("20261224T180000"), 0xDC0B: struct.pack("<I", folder), 0xDC41: struct.pack("<QQ", number, 0), 0xDC44: text(name)}[code]

    def told(self, code, asked):
        if code == 0x9801:
            return 0x2001, numbers("H", *self.PROPERTIES)
        if code == 0x9802 and asked[0] in self.PROPERTIES:
            kind = self.PROPERTIES[asked[0]]
            empty = b"\0" if kind == 0xFFFF else bytes({4: 2, 6: 4, 8: 8, 10: 16}[kind])
            return 0x2001, word(asked[0]) + word(kind) + b"\0" + empty + bytes(5)
        if code == 0x101B:
            start, most = asked[1:3]
            answer, whole = super().told(0x1009, asked)
            return answer, whole[start:start + most] if whole is not None else None
        if code == 0x9805:
            number, _, which, _, deep = asked
            some = [number] if number and not deep else self.inside(number or 0xFFFFFFFF)
            codes = [which] if which in self.PROPERTIES else list(self.PROPERTIES)
            rows = [struct.pack("<IHH", n, c, self.PROPERTIES[c]) + self.value(c, n, about) for n in some if (about := self.about(n)) for c in codes]
            return 0x2001, struct.pack("<I", len(rows)) + b"".join(rows)
        return super().told(code, asked)

    def more(self, code, asked, about):
        if code == 0x9803 and asked[1] in self.PROPERTIES:
            return 0x2001, self.value(asked[1], asked[0], about)
        return 0x2005, None
