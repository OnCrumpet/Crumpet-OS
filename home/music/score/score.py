"""Happy but thoughtful, sixth writing: the same tune and chords as round 4, now written the way each player would play it.

40 bars of four, B major, a steady 90. What round 4 did wrong: every note stopped dead where its written length ended, and
bars came back exactly as they were (one bar of brushes 40 times, two bars of guitar 20 times, eight bars of tune twice).

Every note here has its own strength, chosen by hand for what the phrase does. What the hands add to it is in studio/hands.py.

  A   1-8    asks. Bare and close: two bars out, two bars back, twice. Leads to E5 in bar 7, stays open on C#5
  A'  9-16   says it again, warmer: a slide into the first note, a second voice under the goals, the tune leans over beat three,
             and the player fills bars 10 and 12 alone. Leads to E5 in bar 15 and comes home to B
  B  17-24   turned round. 17-18 speaks, 19-20 answers softer, 21-22 climbs to the one high note (G#5, bar 22), 23-24 lets go
  A' 25-32   remembers: the same tune lighter and with more air, the harp doubles only the goals
  C  33-40   the tune rests. Harp and guitar talk to each other. In bar 40 a pickup leads back into bar 1

Who fills the end of a phrase: harp 4, guitar 8, vibraphone 10 and 12, harp 16, guitar 20, harp 24, guitar 28, bass 32,
guitar 34 and 36, harp 38, vibraphone 40. Never two at once.

One note: "beat key strength length", beats from 0, strength 1 to 127. After it, if wanted: ^ slide in from a half step or
a step below (a short soft note just before), v10 so many thousandths of a second late (a goal the player takes time for).
"""
BARS, TEMPO = 40, 90
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

A1 = "Bmaj9 | G#m7 | Emaj9 | Em69 | D#m7 | G#m7 | C#m9 | F#13"
A2 = "Bmaj9 | G#m7 | Emaj9 | Em69 | D#m7 | G#m7 | C#m9 F#13 | B69"
B = "G#m7 | D#m7 | Emaj9 | B/D# | G#m7 | C#9 | C#m9 | F#9sus"
C = "Emaj9 | D#m7 | C#m9 | Bmaj9 | Emaj9 | Em69 | C#m9 | F#9sus"
CHORDS = [c.split() for part in (A1, A2, B, A2, C) for c in part.split("|")]

# Four strings, lowest first. The bass has the root.
GUITAR = {
    "Bmaj9": "F#3 A#3 C#4 D#4", "Emaj9": "G#3 B3 D#4 F#4", "Em69": "G3 B3 C#4 E4",
    "D#m7": "F#3 A#3 C#4 F#4", "G#m7": "F#3 B3 D#4 F#4", "C#m9": "E3 B3 C#4 G#4", "F#13": "E3 A#3 D#4 G#4",
    "B69": "D#3 G#3 C#4 F#4", "B/D#": "F#3 A#3 D#4 F#4", "C#9": "F3 B3 D#4 G#4", "F#9sus": "E3 B3 C#4 G#4"}

TUNE = {
    1: "0 D#5 72 1.5 v10, 1.5 F#5 54 .5, 2 G#5 66 1, 3 F#5 57 1", 2: "0 D#5 64 3 v12, 3.5 F#4 42 .5",
    3: "0 G#4 60 1.5, 1.5 B4 50 .5, 2 C#5 62 1, 3 B4 52 1", 4: "0 G4 56 3.4 v14",
    5: "0 F#4 58 1.5, 1.5 A#4 50 .5, 2 C#5 62 1, 3 D#5 66 1", 6: "0 B4 60 2, 2 D#5 66 1, 3 F#5 72 1",
    7: "0 E5 82 1.5 v12, 1.5 D#5 62 .5, 2 C#5 64 1, 3 B4 54 1", 8: "0 C#5 60 3.2 v14, 3.5 C#5 46 .5",

    9: "0 D#5 78 1 ^ v8, 1 F#5 60 .5, 1.5 G#5 74 1.5, 3 F#5 60 1", 10: "0 B4 48 2.4, 0 D#5 68 2.4 v10, 2.5 B4 46 .5, 3 C#5 52 .5, 3.5 B4 44 .5",
    11: "0 G#4 64 1, 1 B4 52 .5, 1.5 C#5 70 1.5, 3 B4 54 1", 12: "0 G4 60 2.4 v14, 2.5 C#5 44 .5, 3 B4 50 .5, 3.5 G4 42 .5",
    13: "0 F#4 60 1, 1 A#4 54 .5, 1.5 C#5 68 1.5, 3 D#5 70 1", 14: "0 B4 62 1.5, 1.5 C#5 56 .5, 2 D#5 70 1, 3 F#5 78 1 ^",
    15: "0 G#4 56 1.5, 0 E5 88 1.5 v10, 1.5 D#5 66 .5, 2 C#5 72 1, 3 A#4 58 1", 16: "0 F#4 46 3.6, 0 B4 64 3.6 v14",

    17: "0 F#5 76 2 ^ v8, 2 D#5 62 1, 3 B4 54 1", 18: "0 C#5 66 3.4 v10",
    19: "0 D#5 60 2, 2 B4 50 1, 3 G#4 44 1", 20: "0 A#4 52 2.8 v12, 3 G#4 46 .5, 3.5 A#4 52 .5",
    21: "0 B4 62 1.5, 1.5 C#5 60 .5, 2 D#5 72 1, 3 F#5 80 1", 22: "0 B4 60 1.9, 0 G#5 94 2 v14, 2 F5 74 1.9",
    23: "0 G#4 48 2, 0 E5 74 2 v8, 2 D#5 58 1, 3 B4 50 1", 24: "0 C#5 56 3.2 v14, 3.5 C#5 40 .5",

    25: "0 D#5 66 1 v8, 1 F#5 52 .5, 1.5 G#5 64 1, 2.5 F#5 50 1.5", 26: "0 D#5 60 1.5 v10, 1.5 C#5 46 .5, 2 B4 52 2",
    27: "0 G#4 58 1.5, 1.5 B4 48 .5, 2 C#5 62 1.5 ^, 3.5 B4 44 .5", 28: "0 G4 54 3 v14",
    29: "0 F#4 54 1, 1 A#4 48 .5, 1.5 C#5 64 1.5, 3 D#5 64 1", 30: "0 B4 56 1, 1 D#5 60 1, 2 F#5 74 2 v8",
    31: "0 G#4 50 1.5, 0 E5 80 1.5 v12, 1.5 D#5 58 .5, 2 C#5 62 1 v6, 3 A#4 50 1", 32: "0 F#4 42 3.8, 0 B4 58 3.8 v14",

    37: "0 G#4 52 1.5, 1.5 B4 44 .5, 2 C#5 56 1, 3 B4 46 1", 38: "0 G4 50 3.4 v14", 40: "3 B4 38 .5, 3.5 C#5 48 .5",
}

# A run swells into its last note. Doors between the sections open with a slow rolled chord (see ROLLED).
HARP = {
    4: "1.5 B4 36 .5, 2 E5 44 .5, 2.5 F#5 50 .5, 3 B5 60 1", 7: "0 E6 38 2",
    16: "1.5 G#4 36 .5, 2 C#5 42 .5, 2.5 F#5 48 .5, 3 G#5 54 .5, 3.5 C#6 62 .5",
    18: "2 F#5 42 .5, 2.5 A#5 48 .5, 3 C#6 54 1", 22: "0 G#6 46 2, 2.5 D#5 40 .5, 3 G#5 46 .5, 3.5 B5 50 .5",
    24: "1.5 G#4 38 .5, 2 B4 42 .5, 2.5 E5 48 .5, 3 G#5 54 .5, 3.5 B5 48 .5",
    26: "0 D#6 34 2", 30: "2 F#6 40 2", 31: "0 E6 42 2",
    33: "0 B4 58 1, 1 D#5 50 1, 2 F#5 62 1.5, 3.5 G#5 46 .5", 34: "0 F#5 58 2 v10, 2 C#5 46 2",
    35: "0 G#4 52 1, 1 B4 48 1, 2 D#5 60 1.5, 3.5 E5 46 .5", 36: "0 D#5 56 2 v10, 2 A#4 44 2",
    38: "2 E5 40 .5, 2.5 F#5 46 .5, 3 B5 54 1", 39: "0 G#4 48 1, 1 B4 46 1, 2 E5 58 1, 3 D#5 50 1", 40: "0 C#5 52 2 v10",
}
ROLLED = {9: "F#3 C#4 F#4 C#5 F#5", 17: "G#3 D#4 F#4 B4 D#5", 25: "F#3 C#4 F#4 C#5", 33: "E3 B3 D#4 G#4", 1: "F#3 C#4 F#4"}

# What the guitarist's hand does in each bar. A capital starts a bar on the full chord; see guitar() for what each means.
HAND = ("A B A c | A B a F | A b a c | a B S H | P P P F | P P s p | "
        "a B a F | A b S H | R r R r | A B R e").replace("|", " ").split()
FILLS = {8: "2 C#4 50 .5, 2.5 D#4 46 .5, 3 E4 54 .5, 3.5 F#4 48 .5", 20: "2 D#4 48 .5, 2.5 C#4 42 .5, 3 B3 48 .5, 3.5 A#3 42 .5",
         28: "2 E4 48 .5, 2.5 C#4 42 .5, 3 B3 50 .5, 3.5 G3 44 .5",
         34: "2.5 A#3 40 .5, 3 C#4 48 .5, 3.5 D#4 44 .5", 36: "2.5 A#3 42 .5, 3 C#4 50 .5, 3.5 F#4 46 .5"}

# "x" is a ghost note: a dead string, only felt. The last off-beat leads into the next root by a step.
BASS = {
    1: "0 B2 74 1.9, 2 F#2 58 1.8", 2: "0 G#2 70 1.9, 2 D#2 56 1.3, 3.5 F#2 46 .5", 3: "0 E2 72 1.9, 1.5 x 30 .2, 2 B2 60 1.8",
    4: "0 E2 66 3.2, 3.5 D2 46 .5", 5: "0 D#2 70 1.9, 2 A#2 58 1.8", 6: "0 G#2 72 1.4, 1.5 G#2 46 .4, 2 D#2 62 1.4, 3.5 D2 50 .5",
    7: "0 C#2 78 1.9, 2 G#2 60 1.8", 8: "0 F#2 68 3, 3 G#2 46 .5, 3.5 A#2 54 .5",
    9: "0 B2 80 1.4, 1.5 x 34 .2, 2 F#2 64 1.8", 10: "0 G#2 74 1.9, 2 D#2 60 1, 3 F#2 52 1", 11: "0 E2 76 1.4, 1.5 E2 48 .4, 2 B2 64 1.8",
    12: "0 E2 70 2.8, 3 D#2 46 .5, 3.5 D2 50 .5", 13: "0 D#2 74 1.9, 1.5 x 32 .2, 2 A#2 62 1.8", 14: "0 G#2 76 1.9, 2 B2 64 .9, 3 A2 58 .5, 3.5 D2 54 .5",
    15: "0 C#2 84 1.9, 2 F#2 72 1.9", 16: "0 B2 72 3.2, 3.5 A2 48 .5",
    17: "0 G#2 76 1.9, 2 D#2 60 1.9", 18: "0 D#2 70 1.9, 2 A#2 58 1.4, 3.5 F2 46 .5", 19: "0 E2 64 1.9, 2 B2 52 1.9", 20: "0 D#2 62 3, 3 F#2 46 .5, 3.5 G2 52 .5",
    21: "0 G#2 74 1, 1 A#2 58 1, 2 B2 68 1, 3 D2 66 1", 22: "0 C#2 90 1.9, 2 G#2 70 1.9", 23: "0 C#2 70 1.9, 2 G#2 54 1.9", 24: "0 F#2 62 3.4, 3.5 A#2 46 .5",
    25: "0 B2 70 2.8, 3 F#2 50 1", 26: "0 G#2 66 1.9, 2 D#2 54 1.8", 27: "0 E2 68 1.4, 1.5 x 30 .2, 2 B2 58 1.8", 28: "0 E2 62 3.8",
    29: "0 D#2 68 1.9, 2 A#2 56 1.8", 30: "0 G#2 72 1.4, 1.5 G#2 46 .4, 2 D#2 62 1.4, 3.5 D2 50 .5", 31: "0 C#2 78 1.9, 2 F#2 66 1.9",
    32: "0 B2 68 1.9, 2 B2 50 .9, 3 A2 56 .5, 3.5 F2 52 .5",
    33: "0 E2 60 3.8", 34: "0 D#2 58 3.4", 35: "0 C#2 60 3.8", 36: "0 B1 62 3, 3.5 D#2 42 .5", 37: "0 E2 64 1.9, 2 B2 50 1.8", 38: "0 E2 58 3.8",
    39: "0 C#2 64 1.9, 2 G#2 54 1.9", 40: "0 F#2 62 2.8, 3 G#2 48 .5, 3.5 A#2 56 .5",
}


def key(name):
    return 12 * (int(name[-1]) + 1) + STEP[name[0]] + name.count("#")


def read(bars):
    """[dict(at in beats from the first bar, key, v, long, late in seconds, slide)]"""
    out = []
    for b, text in sorted(bars.items()):
        for item in text.split(","):
            beat, name, v, long, *more = item.split()
            out.append(dict(at=(b - 1) * 4 + float(beat), key=0 if name == "x" else key(name), v=float(v), long=float(long),
                            late=sum(float(m[1:]) for m in more if m[0] == "v") / 1000, slide="^" in more, dead=name == "x"))
    return out


def chord(at):
    c = CHORDS[int(at // 4) % BARS]
    return c[1] if len(c) > 1 and at % 4 >= 2 else c[0]


def strings(at):
    return [key(n) for n in GUITAR[chord(at)].split()]


def strum(at, which, v, spread, down=True, top=1.12):
    """A stroke over some strings, (0 lowest to 3), that ends on the beat. Down strokes lean on the top string, which sings."""
    order = list(which) if down else list(which)[::-1]
    out = []
    for i, s in enumerate(order):
        lean = 1 + (top - 1) * i / max(1, len(order) - 1) if down else 1 - .06 * i
        out.append(dict(at=at, key=strings(at)[s], v=v * lean, string=s, late=-spread * (len(order) - 1 - i), long=9, slide=False,
                        stroke="up" if not down else "brush" if spread >= .02 else "pluck", span=spread * (len(order) - 1)))
    return out


# How strong the guitar is over four bars: it follows the tune out and back.
ARCH = {1: (-3, 0, 3, -2), 5: (0, 3, 6, -4), 9: (2, 3, 4, 0), 13: (3, 6, 9, -2), 17: (3, 0, -3, -5), 21: (3, 9, 0, -5),
        25: (-4, -4, -2, -6), 29: (-1, 3, 5, -4), 33: (-6, -8, -5, -8), 37: (-3, -6, -4, -4)}


def guitar():
    out = []
    for b in range(1, BARS + 1):
        t, h = (b - 1) * 4, HAND[b - 1]
        s = 1.7 * ARCH[(b - 1) // 4 * 4 + 1][(b - 1) % 4]
        add = lambda beat, which, v, spread, down=True: out.extend(strum(t + beat, which, v + s, spread / 1000, down))   # noqa: E731
        all4, top, mid = (0, 1, 2, 3), (1, 2, 3), (1, 2)
        if h in "Aa":                                   # the round 4 bar one: 0, 1.5, 3. Small a: the last one is a touch, and one string answers
            add(0, all4, 62, 14 if h == "A" else 22), add(1.5, top, 46, 7, False)
            add(3, top, 52, 9) if h == "A" else (add(2.5, (2,), 38, 0), add(3, mid, 47, 8))
        elif h in "Bb":                                 # bar two: 0, 1, 2.5
            add(0, all4, 57, 11), add(1, top, 44, 8), add(2.5, top, 52, 7, False)
            if h == "b":
                add(3.5, (1,), 37, 0)
        elif h == "c":                                  # leaves the end of the phrase to somebody else
            add(0, all4, 54, 26), add(1.5, mid, 40, 7, False)
        elif h == "S":                                  # two chords: on one and on three
            add(0, all4, 63, 14), add(2, all4, 60, 12), add(3, top, 48, 8), (add(3.5, (3,), 40, 0) if b == 15 else None)
        elif h == "H":                                  # home: one slow chord that rings
            add(0, all4, 58, 34), add(2, top, 40, 14)
        elif h in "Pp":                                 # picked, one string after the other, over the whole bar
            for i, (q, v) in enumerate(zip((0, 2, 3, 2, 1, 3, 2, 1), (58, 42, 49, 40, 52, 47, 42, 38))):
                if h == "P" or i not in (5, 7):
                    add(i / 2, (q,), v, 0)
            if h == "P" and b % 2:
                add(0, (3,), 48, 0)
        elif h == "s":
            add(0, all4, 56, 24), add(2, top, 45, 12), add(3, (2,), 40, 0)
        elif h in "Rr":                                 # the harp has the tune: a slow roll, and then listen
            add(0, all4, 56, 38), (add(2, top, 42, 18) if h == "R" else None)
        elif h == "e":
            add(0, all4, 54, 30), add(2, mid, 42, 12)
        elif h == "F":
            add(0, all4, 56, 20), add(1, mid, 41, 8)
    return out


def picked():
    """The guitar's own small lines at the end of a phrase."""
    return read(FILLS)


def brushes():
    """(taps, sweeps). Left hand: one sweep a beat, never lifted; it is loudest two thirds of a second after it starts, so it swells into two and four. Right hand: taps that say where two and four are."""
    taps, sweeps = [], []
    tap = lambda b, beat, k, v, late=0: taps.append(dict(at=(b - 1) * 4 + beat, key=k, v=v, long=.5, late=late / 1000))        # noqa: E731
    side, snare, foot = 40, 38, 44
    # Which taps besides two and four. They take turns over four bars, and each section has its own hand.
    even = ((1.5, 30), (2, 24), (3.5, 34)), ((0, 26), (2.5, 32)), ((1.5, 32), (2.5, 27), (3.5, 30)), ((0, 28), (1.5, 28), (2.5, 35))
    talk_back = ((0, 25), (0.5, 22), (2.5, 34)), ((1.5, 33), (3.5, 27)), ((0, 27), (2, 24), (2.5, 30), (3.5, 36)), ((0.5, 26), (2.5, 30))
    light = ((2.5, 28),), ((1.5, 26), (3.5, 30)), ((0, 22), (2.5, 30)), ((1.5, 28),)
    hands = [even, even, talk_back, light, light]
    for b in range(1, BARS + 1):
        s = 2 * ARCH[(b - 1) // 4 * 4 + 1][(b - 1) % 4]
        talk = 33 <= b <= 38
        for q, v in enumerate((70, 58, 74, 54)):
            sweeps.append(dict(at=(b - 1) * 4 + q, key=(60, 61, 60, 61)[(q + b) % 4], v=v + 1.5 * s, long=.9, late=0))
        end8, end4 = b % 8 == 0, b % 4 == 0
        tap(b, 1, snare, 36 + s - (8 if talk else 0), 4)
        if not end8:
            tap(b, 3, snare, 41 + s - (8 if talk else 0), 4)
        if not talk:
            for beat, v in hands[(b - 1) // 8][(b - 1) % 4 if b > 4 else 1]:
                if not (end4 and beat >= 2.5):
                    tap(b, beat, side, v + s)
        if b >= 9 and not talk:
            tap(b, 1, foot, 24 + s / 2), tap(b, 3, foot, 27 + s / 2)
        if b in (8, 24):                                # a small roll that grows into the next section
            for beat, v in ((2.5, 28), (3, 36), (3.5, 33), (3.75, 40)):
                tap(b, beat, snare, v)
        elif b in (16, 32):
            for beat, k, v in ((2.5, side, 28), (3, snare, 38), (3.25, side, 24), (3.5, 47, 34), (3.75, 41, 30)):
                tap(b, beat, k, v)
        elif b == 40:
            tap(b, 3, snare, 36, 4), tap(b, 3.5, side, 32)
        elif end4:
            tap(b, 3.5, snare, 30 + s), (tap(b, 2.75, side, 24) if b in (12, 28) else None)
    return taps, sweeps


def bells(which):
    """While something installs: even eighths that go round the chord. The hand turns the figure over every other bar."""
    shapes = ((0, 1, 2, 3, 2, 1, 2, 1), (0, 2, 1, 3, 2, 3, 1, 2), (0, 1, 2, 3, 2, 1, 2, 3), (3, 2, 1, 2, 3, 2, 1, 0))
    weight = (62, 42, 50, 46, 56, 42, 48, 44)
    out = []
    for b in range(BARS):
        for e, s in enumerate(shapes[b % 4]):
            if e % 2 == (which == "between"):
                at = b * 4 + e / 2
                out.append(dict(at=at, key=strings(at)[s] + (24 if which == "high" else 12), v=weight[e] + (-4, 0, 4, -2)[b % 4], long=9, late=0))
    return out


assert len(CHORDS) == BARS == len(HAND) == len(BASS)
