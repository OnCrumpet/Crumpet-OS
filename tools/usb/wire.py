"""What every pretend USB device has in common, and the cable to QEMU.

QEMU's "usb-redir" hands a USB port to another program: whatever the machine asks the device at that
port comes out of a socket, and whatever is answered goes back in. So a device is a program out here,
and the machine sees it on a real port, with the drivers and rules that a real one would get. Nothing
of it is inside the machine. The messages are those of usbredir's protocol, which its header file
"usbredirproto.h" lists.
"""
import asyncio, collections, socket, struct

SUCCESS, CANCELLED, BROKEN, STALL = 0, 1, 3, 4
LOW, FULL, HIGH = 0, 1, 2
CONTROL, ISO, BULK, INTERRUPT = range(4)
(HELLO, CONNECT, DISCONNECT, RESET, INTERFACES, ENDPOINTS, SET_CONFIG, GET_CONFIG, CONFIG_STATUS, SET_ALT, GET_ALT,
 ALT_STATUS, START_ISO, STOP_ISO, ISO_STATUS, START_INT, STOP_INT, INT_STATUS) = range(18)
CANCEL = 21
CONTROL_PACKET, BULK_PACKET, ISO_PACKET, INT_PACKET = range(100, 104)
# What we can do of what the protocol has: tell our version and packet sizes, and long numbers, which QEMU's
# USB 3 controller insists on.
CAPS = 1 << 1 | 1 << 4 | 1 << 5 | 1 << 6
# A machine that stands still takes nothing. What only repeats itself is dropped then, or it would pile up here.
FULL_CABLE = 1 << 16


def descriptor(kind, *parts):
    """One entry of a USB descriptor: its length, its kind, and the rest. Numbers are single bytes."""
    body = b"".join(bytes([p]) if isinstance(p, int) else p for p in parts)
    return bytes([len(body) + 2, kind]) + body


def word(number):
    return struct.pack("<H", number)


def interface(number, alternative, endpoints, *kind, name=0):
    return descriptor(4, number, alternative, endpoints, *kind, name)


def endpoint(address, kind, size, interval, *more):
    return descriptor(5, address, kind, word(size), interval, *more)


class Device:
    """A device. The kinds of devices change what they need of this."""
    vendor, product, version = 0x1209, 0x0001, 0x0100
    kind = (0, 0, 0)  # class, subclass, protocol; 0 means that each interface says it for itself
    speed = FULL
    strings = ("Crumpet", "Pretend device", "")  # maker, model, serial number
    configuration = b""  # interfaces and endpoints, without the head
    other = {}  # further strings, by their number
    BUTTONS = ()  # what a person can do with it: see press()

    def __init__(self):
        self.did = set()  # words for what the machine did with it, for the tests
        self.cable = None

    # What it says about itself
    def device_descriptor(self):
        return descriptor(1, word(0x0200), *self.kind, 64, word(self.vendor), word(self.product), word(self.version), 1, 2, 3 * bool(self.strings[2]), 1)

    def configuration_descriptor(self):
        count = len({number for number, _ in self.alternatives()})
        return descriptor(2, word(9 + len(self.configuration)), count, 1, 0, 0x80, 250) + self.configuration

    def alternatives(self):
        """(interface, alternative) -> (its class and so on, its endpoints), read from the configuration."""
        found, at, body = {}, 0, self.configuration
        while at < len(body) and body[at]:
            part = body[at:at + body[at]]
            if part[1] == 4:
                now = found[part[2], part[3]] = (tuple(part[5:8]), [])
            elif part[1] == 5:
                size = int.from_bytes(part[4:6], "little")
                now[1].append((part[2], part[3] & 3, (size & 0x7FF) * (1 + (size >> 11 & 3)), part[6]))
            at += body[at]
        return found

    def describe(self, kind, index, language, at):
        """The answer to "tell me about yourself". `at` is the interface that is asked."""
        if kind == 1:
            return self.device_descriptor()
        if kind == 2:
            return self.configuration_descriptor()
        if kind == 6 and self.speed == HIGH:
            return descriptor(6, word(0x0200), *self.kind, 64, 1, 0)
        if kind == 3:
            if index == 0:
                return descriptor(3, word(0x0409))
            text = self.strings[index - 1] if index <= 3 else self.other.get(index)
            return descriptor(3, text.encode("utf-16-le")[:252]) if text else None
        return None

    async def control(self, kind, request, value, index, length, data):
        """Answers with bytes, or with None, which is how a device says no."""
        if kind & 0x7F == 0 and request == 0 or kind & 0x60 == 0 and request in (1, 3):
            return bytes(2)  # Status, and switching features such as waking up.
        if kind in (0x80, 0x81) and request == 6:
            return self.describe(value >> 8, value & 0xFF, index, index if kind == 0x81 else None)
        if kind == 0x02 and request == 1:
            return b""
        return await self.asked(kind, request, value, index, length, data)

    # What the kinds of devices fill in
    async def asked(self, kind, request, value, index, length, data):
        return None

    async def bulk_in(self, address, length):
        """Data for the machine, once there is some."""
        await asyncio.Event().wait()

    async def bulk_out(self, address, data):
        return True

    def interrupt_out(self, address, data):
        pass

    def iso_out(self, address, data):
        pass

    def iso_in(self, address):
        """The next packet of a stream."""
        return b""

    def listens(self, address):
        """The machine began to listen for news at this endpoint."""

    def set_up(self):
        """The machine chose the configuration: it has taken the device."""

    async def lives(self):
        """What it does by itself for as long as it is plugged in."""

    async def press(self, what, seconds):
        raise ValueError(f"it has no {what}")

    # What they can use
    def say(self, address, data):
        self.cable.interrupt(address, data)


class Cable:
    """Connects a device to one port of the machine, for as long as run() goes on."""

    def __init__(self, device, reader, writer):
        self.device, self.reader, self.writer = device, reader, writer
        device.cable = self
        self.long = False  # whether numbers of messages have 64 bits
        self.configured, self.chosen = 0, {}
        self.listening, self.waiting, self.streams, self.asked = set(), {}, {}, {}
        self.turns = collections.defaultdict(asyncio.Lock)  # the machine asks several at once, and counts on their order
        self.taken = asyncio.Event()
        self.asked_once = False
        self.pulled, self.last = False, 0  # out of the port already; when it was last asked for something

    def send(self, kind, body, number=0):
        if self.writer.transport.is_closing():
            return  # It was pulled out in the middle of a word.
        self.writer.write(struct.pack("<IIQ" if self.long else "<III", kind, len(body), number) + body)

    async def pull(self):
        """Out of the port. On a real one whatever is asked then fails at once. QEMU instead forgets what it was
        asked just before, and the machine waits 5 seconds for each. So all of that is answered here first."""
        self.pulled = True
        self.quiet()
        for task in list(self.asked.values()):
            task.cancel()
        clock = asyncio.get_running_loop()
        # It tries again and again, with pauses, while it takes a device and when a disk no longer answers.
        end, pause = clock.time() + 5, 0.6
        self.last = clock.time()
        while clock.time() < min(end, self.last + pause) and not self.writer.transport.is_closing():
            await asyncio.sleep(0.01)

    def full(self):
        return self.writer.transport.get_write_buffer_size() > FULL_CABLE

    def shorten(self):
        """For devices that never stop talking. A machine that stands still, or is slow, does not read. What was said
        meanwhile would wait in the socket, half a minute of it, and a button pressed after that came as late."""
        self.writer.get_extra_info("socket").setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 1)  # the least there is

    def behind(self):
        return self.writer.transport.get_write_buffer_size() > 0

    def interrupt(self, address, data):
        if address not in self.listening:
            self.waiting.setdefault(address, []).append(data)
            del self.waiting[address][:-8]
        elif not self.full() and not self.pulled:
            self.send(INT_PACKET, struct.pack("<BBH", address, SUCCESS, len(data)) + data)

    def endpoints_now(self):
        """Tells the machine's port which endpoints there are, as that changes with what was chosen."""
        rows = [[255, 0, 0, 0] for _ in range(32)]
        rows[0][0] = rows[16][0] = CONTROL
        rows[0][3] = rows[16][3] = 64
        there = self.device.alternatives()
        for number in {n for n, _ in there}:
            for address, kind, size, interval in there[number, self.chosen.get(number, 0)][1] if (number, self.chosen.get(number, 0)) in there else ():
                if self.device.speed == HIGH and kind in (ISO, INTERRUPT):
                    interval = 1 << interval - 1
                rows[(address & 0x80) >> 3 | address & 15] = [kind, interval, number, size]
        types, intervals, numbers, sizes = zip(*rows)
        self.send(ENDPOINTS, bytes(types) + bytes(min(i, 255) for i in intervals) + bytes(numbers) + struct.pack("<32H", *sizes))

    def interfaces_now(self):
        there = {n: k for (n, a), (k, _) in self.device.alternatives().items() if a == 0}
        columns = [list(there), *([k[i] for k in there.values()] for i in range(3))] if there else [[0], [255], [0], [0]]
        self.send(INTERFACES, struct.pack("<I", len(columns[0])) + b"".join(bytes(c).ljust(32, b"\0") for c in columns))

    async def run(self):
        everything = []
        try:
            kind, _, body = await self.read()
            if kind != HELLO:
                raise ConnectionError("QEMU did not greet")
            self.send(HELLO, b"Crumpet's USB drawer".ljust(64, b"\0") + struct.pack("<I", CAPS))
            self.long = True
            d = self.device
            self.interfaces_now()
            self.endpoints_now()
            self.send(CONNECT, struct.pack("<BBBBHHH", d.speed, *d.kind, d.vendor, d.product, d.version))
            everything.append(asyncio.create_task(d.lives()))
            while True:
                self.heard(*await self.read())
        except (asyncio.IncompleteReadError, ConnectionError):
            pass  # The machine is gone.
        finally:
            for task in (*everything, *self.streams.values(), *self.asked.values()):
                task.cancel()
            self.writer.close()

    async def read(self):
        size = "<IIQ" if self.long else "<III"
        kind, length, number = struct.unpack(size, await self.reader.readexactly(struct.calcsize(size)))
        return kind, number, await self.reader.readexactly(length)

    def heard(self, kind, number, body):
        d = self.device
        if self.pulled:
            return self.nobody_there(kind, number, body)
        if kind == RESET:
            self.configured, self.chosen = 0, {}
            self.quiet()
        elif kind == SET_CONFIG:
            self.quiet()
            self.configured, self.chosen = body[0], {}
            self.endpoints_now()
            self.send(CONFIG_STATUS, bytes([SUCCESS, body[0]]), number)
            if body[0]:
                self.taken.set()
                d.set_up()
        elif kind == GET_CONFIG:
            self.send(CONFIG_STATUS, bytes([SUCCESS, self.configured]), number)
        elif kind == SET_ALT:
            there = tuple(body) in d.alternatives()
            if there:
                self.chosen[body[0]] = body[1]
                self.endpoints_now()
            self.send(ALT_STATUS, bytes([SUCCESS if there else STALL, *body]), number)
        elif kind == GET_ALT:
            self.send(ALT_STATUS, bytes([SUCCESS, body[0], self.chosen.get(body[0], 0)]), number)
        elif kind == START_INT:
            self.send(INT_STATUS, bytes([SUCCESS, body[0]]), number)
            self.listening.add(body[0])
            for data in self.waiting.pop(body[0], ()):
                self.interrupt(body[0], data)
            d.listens(body[0])
        elif kind == STOP_INT:
            self.listening.discard(body[0])
            self.send(INT_STATUS, bytes([SUCCESS, body[0]]), number)
        elif kind == START_ISO:
            address, together = body[0], body[1]
            self.send(ISO_STATUS, bytes([SUCCESS, address]), number)
            if address & 0x80:
                self.end_stream(address)
                self.streams[address] = asyncio.create_task(self.stream(address, together))
        elif kind == STOP_ISO:
            self.end_stream(body[0])
            self.send(ISO_STATUS, bytes([SUCCESS, body[0]]), number)
        elif kind == INT_PACKET:
            self.send(INT_PACKET, body[:1] + bytes([SUCCESS]) + body[2:4], number)
            d.interrupt_out(body[0], body[4:])
        elif kind == ISO_PACKET:
            d.iso_out(body[0], body[4:])
        elif kind == CONTROL_PACKET:
            self.asked_once = True
            self.start(number, self.answer_control(number, body))
        elif kind == BULK_PACKET:
            self.start(number, self.answer_bulk(number, body))
        elif kind == CANCEL and number in self.asked:
            self.asked[number].cancel()

    def nobody_there(self, kind, number, body):
        self.last = asyncio.get_running_loop().time()
        self.asked_once = self.asked_once or kind == CONTROL_PACKET
        if kind in (CONTROL_PACKET, BULK_PACKET):
            self.start(number, (self.answer_control if kind == CONTROL_PACKET else self.answer_bulk)(number, body))
        elif kind in (SET_CONFIG, GET_CONFIG):
            self.send(CONFIG_STATUS, bytes([BROKEN, 0]), number)
        elif kind in (SET_ALT, GET_ALT):
            self.send(ALT_STATUS, bytes([BROKEN, body[0], 0]), number)
        elif kind in (START_INT, STOP_INT):
            self.send(INT_STATUS, bytes([BROKEN, body[0]]), number)
        elif kind in (START_ISO, STOP_ISO):
            self.send(ISO_STATUS, bytes([BROKEN, body[0]]), number)
        elif kind == INT_PACKET:
            self.send(INT_PACKET, body[:1] + bytes([BROKEN]) + body[2:4], number)

    def quiet(self):
        self.listening.clear()
        for address in list(self.streams):
            self.end_stream(address)

    def end_stream(self, address):
        if task := self.streams.pop(address, None):
            task.cancel()

    def start(self, number, answer):
        task = self.asked[number] = asyncio.create_task(answer)
        task.add_done_callback(lambda _: self.asked.pop(number, None) if self.asked.get(number) is task else None)

    async def answer_control(self, number, body):
        address, request, kind, _, value, index, length = struct.unpack("<BBBBHHH", body[:10])

        def back(status, data=b"", size=0):
            self.send(CONTROL_PACKET, struct.pack("<BBBBHHH", address, request, kind, status, value, index, size) + data, number)
        if self.pulled:
            return back(BROKEN)
        try:
            data = await self.device.control(kind, request, value, index, length, body[10:])
        except asyncio.CancelledError:
            return back(BROKEN if self.pulled else CANCELLED)
        if data is None:
            back(STALL)
        elif kind & 0x80:
            back(SUCCESS, data[:length], len(data[:length]))
        else:
            back(SUCCESS, b"", length)

    async def answer_bulk(self, number, body):
        address, _, low, stream, high = struct.unpack("<BBHIH", body[:10])

        def back(status, data=b"", size=0):
            self.send(BULK_PACKET, struct.pack("<BBHIH", address, status, size & 0xFFFF, stream, size >> 16) + data, number)
        if self.pulled:
            return back(BROKEN)
        try:
            async with self.turns[address]:
                if address & 0x80:
                    data = await self.device.bulk_in(address, high << 16 | low)
                    back(STALL) if data is None else back(SUCCESS, data, len(data))
                else:
                    back(SUCCESS if await self.device.bulk_out(address, body[10:]) else STALL, b"", high << 16 | low)
        except asyncio.CancelledError:
            back(BROKEN if self.pulled else CANCELLED)

    async def stream(self, address, together):
        """Sends a stream in time: a packet for each interval, a few at once."""
        interval = next(i for (_, a), (_, ends) in self.device.alternatives().items() for e, _, _, i in ends if e == address)
        each = (1 << interval - 1) / 8000 if self.device.speed == HIGH else interval / 1000
        clock = asyncio.get_running_loop()
        due = clock.time()
        while True:
            for _ in range(together):
                data = self.device.iso_in(address)
                if not self.full():
                    self.send(ISO_PACKET, struct.pack("<BBH", address, SUCCESS, len(data)) + data)
            due = max(due + together * each, clock.time() - 0.2)
            await asyncio.sleep(max(0, due - clock.time()))
