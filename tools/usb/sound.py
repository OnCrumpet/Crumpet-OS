"""Headsets, speakers, microphones and a hi-fi converter: everything that plays or hears."""
import asyncio, math, struct
from hid import HIGHEST, INPUT, LOWEST, OPEN, CLOSE, PAGE, SIZE, COUNT, USAGE, Hid, hid_interface, items
from wire import HIGH, Device, descriptor, endpoint, interface, word


def three(number):
    return number.to_bytes(3, "little")


def association(first, count, *kind):
    return descriptor(0x0B, first, count, *kind, 0)


def sound_card(first=0, speakers=0, microphones=0, out=0x03, into=0x84, terminal=(0x0301, 0x0201), interval=1):
    """The interfaces of a sound card (USB Audio 1.0) at 48 kHz: one to steer it, one for each direction.
    `interval` is for one packet in a thousandth of a second: 1, or 4 for a fast device."""
    parts, streams, number = b"", [], first
    if speakers:
        number += 1
        streams.append((number, speakers, 1, out))
        parts += (descriptor(0x24, 2, 1, word(0x0101), 0, speakers, word(3 if speakers == 2 else 0x33), 0, 0)
                  + descriptor(0x24, 6, 2, 1, 1, 3, *[0] * speakers, 0) + descriptor(0x24, 3, 3, word(terminal[0]), 0, 2, 0))
    if microphones:
        number += 1
        streams.append((number, microphones, 6, into))
        parts += (descriptor(0x24, 2, 4, word(terminal[1]), 0, microphones, word(0), 0, 0)
                  + descriptor(0x24, 6, 5, 4, 1, 3, *[0] * microphones, 0) + descriptor(0x24, 3, 6, word(0x0101), 0, 5, 0))
    numbers = bytes(n for n, *_ in streams)
    body = interface(first, 0, 0, 1, 1, 0) + descriptor(0x24, 1, word(0x0100), word(8 + len(numbers) + len(parts)), len(numbers), numbers) + parts
    for number, channels, entity, address in streams:
        body += (interface(number, 0, 0, 1, 2, 0) + interface(number, 1, 1, 1, 2, 0)
                 + descriptor(0x24, 1, entity, 1, word(1)) + descriptor(0x24, 2, 1, channels, 2, 16, 1, three(48000))
                 + endpoint(address, 0x0D if address & 0x80 else 0x09, 96 * channels, interval, 0, 0) + descriptor(0x25, 1, 0, 0, word(0)))
    return body


class Sound:
    """What a sound card answers, for any device that has one. It notices whether what it plays is silence."""
    MICROPHONES, OUT = 0, 0x03
    volume = {}

    def hears(self, data):
        if any(data):
            self.did.add("played")

    def iso_out(self, address, data):
        self.hears(data)

    def iso_in(self, address):
        """A quiet tone of 440 Hz, a thousandth of a second of it."""
        at = self.at = getattr(self, "at", 0) + 48
        self.did.add("listened")
        return b"".join(struct.pack("<h", int(3000 * math.sin(2 * math.pi * 440 * (at + i) / 48000))) * self.MICROPHONES for i in range(48))

    def sound_asked(self, kind, request, value, index, data):
        """Volume and silence. In steps of 1/256 dB, from -60 to 0."""
        entity, control = index >> 8, value >> 8
        if kind == 0x22 and request == 1:
            return b""  # how fast to play: there is one speed only
        if kind == 0xA2 and request == 0x81:
            return three(48000)
        if entity not in (2, 5):
            return None
        if kind == 0x21 and request == 1:
            self.volume = {**self.volume, (entity, control): data}
            return b""
        if kind == 0xA1 and control == 1 and request == 0x81:
            return self.volume.get((entity, 1), b"\0")
        if kind == 0xA1 and control == 2 and request in (0x81, 0x82, 0x83, 0x84):
            return {0x81: self.volume.get((entity, 2), struct.pack("<h", -20 * 256)), 0x82: struct.pack("<h", -60 * 256), 0x83: word(0), 0x84: word(256)}[request]
        return None


FOUR_BUTTONS = items((PAGE, 12), (USAGE, 1), (OPEN, 1), (LOWEST, 0), (HIGHEST, 1), (SIZE, 1), (COUNT, 4), (USAGE, 0xE9), (USAGE, 0xEA), (USAGE, 0xE2),
                (USAGE, 0xCD), (INPUT, 2), (COUNT, 4), (INPUT, 1), CLOSE)


class Headset(Sound, Hid):
    """A headset with a cable: sound, a microphone, and buttons for the volume."""
    vendor, product = 0x1209, 0xC201
    strings = ("Crumpet", "Pretend Headset", "0001")
    MICROPHONES = 1
    BUTTONS = ("louder", "quieter", "mute", "play")
    reports = {3: FOUR_BUTTONS}
    configuration = sound_card(0, 2, 1, terminal=(0x0402, 0x0402)) + hid_interface(3, FOUR_BUTTONS, 0x81, 1, 10)

    async def asked(self, kind, request, value, index, length, data):
        answer = self.sound_asked(kind, request, value, index, data)
        return answer if answer is not None else await super().asked(kind, request, value, index, length, data)

    async def press(self, what, seconds):
        if what not in self.BUTTONS:
            raise ValueError(f"it has no {what}")
        self.say(0x81, bytes([1 << self.BUTTONS.index(what)]))
        await asyncio.sleep(seconds)
        self.say(0x81, b"\0")


class WirelessHeadset(Headset):
    """The small stick of a wireless headset. To the TV it is a sound card, whether anybody wears the headset or not."""
    product = 0xC205
    strings = ("Crumpet", "Pretend Wireless Headset", "0005")


class Speakers(Sound, Device):
    """A pair of speakers."""
    vendor, product = 0x1209, 0xC202
    strings = ("Crumpet", "Pretend Speakers", "0002")
    configuration = sound_card(0, 2)

    async def asked(self, kind, request, value, index, length, data):
        return self.sound_asked(kind, request, value, index, data)


class Microphone(Speakers):
    """A microphone for a desk, which cannot play."""
    product = 0xC203
    strings = ("Crumpet", "Pretend Microphone", "0003")
    MICROPHONES = 1
    configuration = sound_card(0, 0, 1)


class Converter(Sound, Device):
    """A converter for a hi-fi system (USB Audio 2.0): fast, with speeds to choose from and 32 bits."""
    vendor, product, speed, kind = 0x1209, 0xC204, HIGH, (0xEF, 2, 1)
    strings = ("Crumpet", "Pretend Hi-Fi Converter", "0004")
    SPEEDS = (44100, 48000, 96000)
    configuration = (association(0, 2, 1, 0, 0x20) + interface(0, 0, 0, 1, 1, 0x20)
                     + descriptor(0x24, 1, word(0x0200), 8, word(9 + 8 + 17 + 12), 0)
                     + descriptor(0x24, 0x0A, 9, 3, 7, 0, 0)
                     + descriptor(0x24, 2, 1, word(0x0101), 0, 9, 2, struct.pack("<I", 3), 0, word(0), 0)
                     + descriptor(0x24, 3, 3, word(0x0301), 0, 1, 9, word(0), 0)
                     + interface(1, 0, 0, 1, 2, 0x20) + interface(1, 1, 1, 1, 2, 0x20)
                     + descriptor(0x24, 1, 1, 0, 1, struct.pack("<I", 1), 2, struct.pack("<I", 3), 0) + descriptor(0x24, 2, 1, 4, 32)
                     + endpoint(0x03, 0x0D, 784, 4) + descriptor(0x25, 1, 0, 0, 0, word(0)))

    def __init__(self):
        super().__init__()
        self.now = 48000

    async def asked(self, kind, request, value, index, length, data):
        if index >> 8 == 9 and value >> 8 == 1:
            if kind == 0x21 and request == 1:
                self.now = int.from_bytes(data, "little")
                return b""
            if request == 1:
                return struct.pack("<I", self.now)
            if request == 2:
                return word(len(self.SPEEDS)) + b"".join(struct.pack("<III", s, s, 0) for s in self.SPEEDS)
        if index >> 8 == 9 and value >> 8 == 2 and request == 1:
            return b"\1"  # Its clock is steady.
        return None
