#!/usr/bin/env python3
"""Makes a pretend aerial, to try Live TV without a tuner. Needs ffmpeg.

    python3 air.py FOLDER [--minutes 3] [--kind atsc|dvb]
    CRUMPET_LIVE_AIR=FOLDER crumpet-live

Two frequencies with moving test pictures, sound, captions, a guide for a day that begins now, one encrypted
channel and one radio station. All names and programmes are made up. The first frequency is 1080i, as
most HD channels in the air are, so stripes would show if nothing took them out.
"""
import argparse, os, struct, subprocess, sys, time

P = 188


def crc(data):
    c = 0xFFFFFFFF
    for b in data:
        c ^= b << 24
        for _ in range(8):
            c = ((c << 1) ^ (0x04C11DB7 if c & 0x80000000 else 0)) & 0xFFFFFFFF
    return struct.pack(">I", c)


def section(table, ext, body, number=0, last=0, private=0x30):
    head = struct.pack(">HBBB", ext, 0xC1, number, last)
    n = len(head) + len(body) + 4
    whole = bytes([table, 0x80 | private | n >> 8, n & 255]) + head + body
    return whole + crc(whole)


class Pid:
    def __init__(self, pid):
        self.pid, self.count = pid, 0

    def packets(self, one):
        data, out, first = b"\0" + one, [], True
        while data:
            part, data = data[:184], data[184:]
            out.append(struct.pack(">BHB", 0x47, (0x4000 if first else 0) | self.pid, 0x10 | self.count) + part.ljust(184, b"\xff"))
            self.count, first = (self.count + 1) & 15, False
        return out


SHOWS = [("Morning at the Harbour", "Boats come in, and somebody has to count them.", 60), ("The Long Way Round", "Two friends cross a small country on foot.", 45),
         ("News", "What happened, briefly.", 15), ("Goal by Goal", "The match of the week, live from the ground.", 120), ("Grandmother's Kitchen", "Today: bread that forgives mistakes.", 30),
         ("Café für Älteres", "Songs from another time.", 30), ("Under the Ice", "A film about the quiet half of the year.", 90)]


def shows(shift, start, hours=26):
    at, i, out = start - 1200 - shift * 300, shift, []
    while at < start + hours * 3600:
        title, about, minutes = SHOWS[i % len(SHOWS)]
        out.append((i & 0x3FFF, at, minutes * 60, title, about))
        at, i = at + minutes * 60, i + 1
    return out


# --- North America: A/65
def mss(text):
    data = text.encode("latin-1")
    return b"\x01eng\x01\x00\x00" + bytes([len(data)]) + data


def atsc(channels, now):
    base, out = Pid(0x1FFB), []
    gps = lambda t: int(t) - 315964800 + 18
    kinds, tables = [], []
    for k in range(6):
        eit, ett = Pid(0x1D00 + k), Pid(0x1E00 + k)
        begin = int(now) // 10800 * 10800 + k * 10800
        size = 0
        for c in channels:
            some = [s for s in shows(c["shift"], int(now)) if s[1] < begin + 10800 and s[1] + s[2] > begin]
            body = bytes([0, len(some)])
            for i, at, long, title, about in some:
                t = mss(title)
                body += struct.pack(">HI", 0xC000 | i, gps(at)) + (0xD00000 | long).to_bytes(3, "big") + bytes([len(t)]) + t + b"\xf0\x00"
                text = section(0xCC, i, b"\0" + struct.pack(">I", c["source"] << 16 | i << 2 | 2) + mss(about), private=0x70)
                tables.append((ett, text))
            one = section(0xCB, c["source"], body, private=0x70)
            size += len(one)
            tables.append((eit, one))
        kinds += [(0x100 + k, eit.pid, size), (0x200 + k, ett.pid, 1000)]
    vct = bytes([0, len(channels)])
    for c in channels:
        name = c["name"][:7].ljust(7, "\0").encode("utf-16-be")
        vct += name + (0xF00000 | c["major"] << 10 | c["minor"]).to_bytes(3, "big") + bytes([4]) + struct.pack(">IHHHHH", 0, 0x0B01, c["program"], (0x2000 if c.get("locked") else 0) | 0x0DC0 | 2, c["source"], 0xFC00)
    tables.append((base, section(0xC8, 0x0B01, vct + b"\xfc\x00", private=0x70)))
    mgt = struct.pack(">BH", 0, len(kinds)) + b"".join(struct.pack(">HHBIH", k, 0xE000 | pid, 0xE1, size, 0xF000) for k, pid, size in kinds) + b"\xf0\x00"
    tables.append((base, section(0xC7, 0, mgt, private=0x70)))
    tables.append((base, section(0xCD, 0, b"\0" + struct.pack(">IBH", gps(now), 18, 0), private=0x70)))
    return tables


# --- Elsewhere: EN 300 468
def dvb_text(text):
    return b"\x15" + text.encode()


def dvb(channels, now, stream):
    names, numbers, guide = Pid(0x11), Pid(0x10), Pid(0x12)
    tables, sdt, lcn = [], struct.pack(">HB", 0x233A, 0xFF), b""
    for c in channels:
        name = dvb_text(c["name"])
        about = bytes([2 if c.get("radio") else 0x19, 0]) + bytes([len(name)]) + name
        sdt += struct.pack(">HBH", c["program"], 0xFF, 0x8000 | (0x1000 if c.get("locked") else 0) | len(about) + 2) + bytes([0x48, len(about)]) + about
        lcn += struct.pack(">HH", c["program"], 0xFC00 | c["number"])
        for n, (i, at, long, title, about) in enumerate(shows(c["shift"], int(now))):
            day = time.gmtime(at)
            bcd = lambda v: v // 10 << 4 | v % 10
            t, a = dvb_text(title), dvb_text(about)
            d = b"eng" + bytes([len(t)]) + t + bytes([len(a)]) + a
            body = struct.pack(">HHBB", stream, 0x233A, 0, 0x50) + struct.pack(">HH", i, at // 86400 + 40587) + bytes([bcd(day.tm_hour), bcd(day.tm_min), bcd(day.tm_sec), bcd(long // 3600), bcd(long // 60 % 60), 0])
            body += struct.pack(">H", 0x8000 | len(d) + 2) + bytes([0x4D, len(d)]) + d
            tables.append((guide, section(0x50, c["program"], body, n * 8 & 255, 248)))
    tables.append((names, section(0x42, stream, sdt)))
    private = b"\x5f\x04\x00\x00\x23\x3a" + bytes([0x83, len(lcn)]) + lcn
    inner = struct.pack(">HHH", stream, 0x233A, 0xF000 | len(private)) + private
    tables.append((numbers, section(0x40, 0x233A, struct.pack(">HH", 0xF000, 0xF000 | len(inner)) + inner)))
    return tables


# --- Captions as North America hides them in the picture (CEA-608 within A/53), two letters for each
def pairs(text):
    odd = lambda b: b | (0 if bin(b).count("1") % 2 else 0x80)
    data = b"\x14\x25\x14\x2d\x14\x70" + text.encode("ascii").ljust(len(text) + len(text) % 2, b" ")
    return [bytes([odd(data[i]), odd(data[i + 1])]) for i in range(0, len(data), 2)]


def with_captions(video):
    """VIDEO is MPEG-2 without B pictures. Each second and a half there is a new line."""
    out, at, picture, waiting = [], 0, 0, []
    while (found := video.find(b"\0\0\1\0", at)) >= 0:
        # Behind the picture's own extension, and before its first slice
        slice_ = video.index(b"\0\0\1\1", found + 4)
        if picture % 45 == 0:
            waiting = pairs(f"Caption number {picture // 45 + 1}")
        pair = waiting.pop(0) if waiting else b"\x80\x80"
        out += [video[at:slice_], b"\0\0\1\xb2GA94\3\xc2\xff\xfc" + pair + b"\xf9\0\0\xff"]
        at, picture = slice_, picture + 1
    return b"".join(out + [video[at:]])


def make(path, channels, tables, seconds, interlaced):
    args, maps, own = ["ffmpeg", "-v", "error", "-y"], [], []
    video = ["-c:v", "mpeg2video", "-b:v", "6M", "-maxrate", "7M", "-bufsize", "3M", "-g", "15"] + (["-flags", "+ilme+ildct"] if interlaced else [])
    if interlaced is None:
        video = ["-c:v", "libx264", "-preset", "ultrafast", "-b:v", "3M", "-g", "30"]
    for i, c in enumerate(channels):
        size = "1920x1080" if interlaced else "1280x720"
        source = ["-f", "lavfi", "-i", ("smptehdbars" if i % 2 else "testsrc2") + f"=s={size}:r=60000/1001,format=yuv420p" + (",interlace" if interlaced else "")]
        if c.get("captions"):
            own.append(f"{path}.{i}.m2v")
            subprocess.run(["ffmpeg", "-v", "error", "-y"] + source + ["-t", str(seconds)] + video + ["-f", "mpeg2video", own[-1]], check=True)
            with open(own[-1], "rb") as file:
                patched = with_captions(file.read())
            with open(own[-1], "wb") as file:
                file.write(patched)
            source = ["-r", "30000/1001", "-f", "mpegvideo", "-i", own[-1]]
        args += source
        args += ["-f", "lavfi", "-i", f"sine=f={220 * (i + 2)}:b=2:r=48000"]
        if not c.get("radio"):
            maps += ["-map", f"{2 * i}:v"]
        maps += ["-map", f"{2 * i + 1}:a"]
        if c.get("two"):
            maps += ["-map", f"{2 * i + 1}:a"]
    streams, copied, n = [], [], 0
    for c in channels:
        mine = (0 if c.get("radio") else 1) + (2 if c.get("two") else 1)
        streams.append(f"program_num={c['program']}:" + ":".join(f"st={n + k}" for k in range(mine)))
        if c.get("captions"):
            copied += [f"-c:{n}", "copy", f"-bsf:{n}", "setts=ts=N*1001/30000/TB"]
        if c.get("two"):
            maps += [f"-metadata:s:{n + 1}", "language=eng", f"-metadata:s:{n + 2}", "language=spa"]
        n += mine
    raw = path + ".raw"
    subprocess.run(args + maps + ["-t", str(seconds)] + video + copied + ["-c:a", "ac3", "-b:a", "192k"] + sum((["-program", s] for s in streams), []) + ["-pcr_period", "40", "-f", "mpegts", raw], check=True)
    locked = [c["program"] for c in channels if c.get("locked")]
    data = open(raw, "rb").read()
    for file in own + [raw]:
        os.remove(file)
    # Which packets belong to a channel that is to be encrypted
    lists, shut = {}, set()
    for at in range(0, min(len(data), P * 3000), P):
        pid = struct.unpack(">H", data[at + 1:at + 3])[0] & 0x1FFF
        if pid == 0:
            for k in range(at + 13, at + 13 + 4 * len(channels), 4):
                prog, where = struct.unpack(">HH", data[k:k + 4])
                lists[where & 0x1FFF] = prog
        elif lists.get(pid) in locked:
            k = at + 17
            while k + 5 <= at + 5 + 3 + (struct.unpack(">H", data[at + 6:at + 8])[0] & 0xFFF) - 4:
                shut.add(struct.unpack(">H", data[k + 1:k + 3])[0] & 0x1FFF)
                k += 5 + (struct.unpack(">H", data[k + 3:k + 5])[0] & 0xFFF)
    with open(path, "wb") as out:
        turn = 0
        for at in range(0, len(data), P):
            one = data[at:at + P]
            pid = struct.unpack(">H", one[1:3])[0] & 0x1FFF
            if pid in (0x10, 0x11):
                continue
            if pid in shut:
                one = one[:3] + bytes([one[3] | 0x80]) + one[4:]
            out.write(one)
            # One table for each forty packets: all of them come round every second or two.
            if at // P % 40 == 0:
                where, table = tables[turn % len(tables)]
                turn += 1
                out.write(b"".join(where.packets(table)))


if __name__ == "__main__":
    ask = argparse.ArgumentParser()
    ask.add_argument("folder")
    ask.add_argument("--minutes", type=float, default=3)
    ask.add_argument("--kind", default="atsc")
    a = ask.parse_args()
    os.makedirs(a.folder, exist_ok=True)
    now, long = time.time(), a.minutes * 60
    if a.kind == "atsc":
        one = [dict(program=3, major=5, minor=1, name="HARBOR", source=1, shift=0, two=True, captions=True), dict(program=4, major=5, minor=2, name="FIELDS", source=2, shift=3)]
        two = [dict(program=1, major=11, minor=1, name="NORTH", source=1, shift=1), dict(program=2, major=11, minor=2, name="VAULT", source=2, shift=2, locked=True)]
        make(f"{a.folder}/ATSC-473000000.ts", one, atsc(one, now), long, True)
        make(f"{a.folder}/ATSC-177000000.ts", two, atsc(two, now), long, False)
    else:
        one = [dict(program=101, number=1, name="Hafen TV", shift=0), dict(program=102, number=2, name="Поле", shift=3)]
        two = [dict(program=201, number=7, name="Norden", shift=1), dict(program=202, number=8, name="Tresor", shift=2, locked=True), dict(program=203, number=70, name="Radio Welle", shift=4, radio=True)]
        make(f"{a.folder}/DVBT-474000000.ts", one, dvb(one, now, 1), long, True)
        make(f"{a.folder}/DVBT2-650000000.ts", two, dvb(two, now, 2), long, None)
