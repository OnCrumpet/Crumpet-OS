"""The ambience behind round six: a soft bed of held notes that follows the chords. It changes none of the piece's own notes.

  python songs/home-music/ambience.py            out/stems/ambience.wav and ambience-alone.wav, after song.py; out/ambience.txt: how loud

There are moments in which all players fade and only the ambience stays. ambience-alone.wav joins it then, and gives it what it lacks without them:
a ground, low cellos on the root of each chord, and something that moves, a bowed vibraphone that recalls the tune in one long note a bar.

Violas and cellos hold two or three notes of each chord, and a bowed vibraphone a higher one now and then. A voice moves only when the chord
no longer has its note, at most a few half steps, and no two voices breathe at once, so nothing marks a beat: that belongs to the players.
It comes in thin, is fullest at the piece's high point (bar 22) and thins out again.

How loud: LEVELS, in dB under the tune, both measured where they are loudest (the upper 5 % of 3-second stretches). In the first round
held pads and a drone were 4 dB over the tune, which was too strong; 16 dB under it was too faint. Both stems are written as loud as they are when they are alone; behind the players the ambience is softer, by LEVELS.
"""
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(os.path.dirname(HERE))]
import score as S                                                     # noqa: E402
import song                                                           # noqa: E402
from studio import hands, mix                                         # noqa: E402

LEVELS = {"clear": 11, "present": 7}                                  # behind the players
ALONE = 3                                                             # it and what joins it, together
# (instrument, lowest and highest key, where it starts, the most bars on one bow, strength, the bars it plays in)
ALL = range(1, S.BARS + 1)
VOICES = [("cellos", 47, 56, 54, 3, 50, ALL), ("violas", 54, 63, 59, 3, 46, ALL),
          ("violas", 59, 68, 63, 2, 40, [*range(9, 25), *range(29, 33), *range(37, 40)])]
GLASS = {4: "B4", 8: "C#5", 12: "B4", 16: "F#4", 18: "C#5", 20: "F#4", 22: "D#5", 24: "B4", 28: "B4", 32: "F#4", 34: "A#4", 38: "B4", 40: "C#5"}
SHAPE = [(1, -2), (8, -1), (9, 0), (16, -1), (17, 0), (22, 2), (24, -1), (25, -2), (32, -1), (33, -1), (37, 0), (40, -2), (41, -2)]   # (bar, dB)


def tones(bar):
    """The notes that sound in a bar, without their octaves. A bar with two chords: what both have, or the first one's."""
    a, b = ({k % 12 for k in S.strings(4 * (bar - 1) + q)} for q in (0, 2))
    return a & b if len(a & b) >= 3 else a


def held():
    """{instrument: notes}: (start, length, key, strength, how)."""
    out, taken = {}, [set() for _ in range(S.BARS + 2)]
    for n, (inst, lo, hi, at, most, v, bars) in enumerate(VOICES):
        h, bar, bars = hands.Hand(80 + n), 1, set(bars)
        while bar <= S.BARS:
            if bar not in bars:
                bar += 1
                continue
            free = [k for k in range(lo, hi + 1) if k % 12 in tones(bar) - taken[bar]] or [k for k in range(lo, hi + 1) if k % 12 in tones(bar)]
            at = min(free, key=lambda k: (abs(k - at), k))
            end = bar + 1
            while end <= S.BARS and end in bars and end - bar < most and at % 12 in tones(end) - taken[end]:
                end += 1
            for b in range(bar, end):
                taken[b].add(at % 12)
            start = song.BEAT * 4 * (bar - 1) + (.12 * n + abs(h.wander("t", .08)) if bar > 1 else .1 * n)
            stop = song.BEAT * 4 * (end - 1) + .35
            out.setdefault(inst, []).append((start, stop - start, at, v + h.wander("v", 3), {"attack": .9, "release": 1.6}))
            bar = end
    out["vibraphone-bowed"] = [(4 * song.BEAT * (b - 1) + .5, 4.6 if S.key(k) % 12 in tones(b % S.BARS + 1) else 1.9, S.key(k), 40, {"release": 1.8})
                               for b, k in GLASS.items()]
    return out


def alone():
    """What joins when the players have left: {instrument: notes}."""
    low, far = [], []
    h = hands.Hand(90)
    for b in range(1, S.BARS + 1):
        names = S.CHORDS[b - 1][0].split("/")
        root = 36 + (S.STEP[names[-1][0]] + names[-1].count("#", 0, 2)) % 12
        if low and low[-1][2] == root:
            low[-1] = (low[-1][0], low[-1][1] + 4 * song.BEAT, *low[-1][2:])
        else:
            low.append((4 * song.BEAT * (b - 1) + abs(h.wander("t", .1)), 4 * song.BEAT + .5, root, 44 + h.wander("v", 3), {"attack": 1.1, "release": 1.8}))
    tune = S.read(S.TUNE) + S.read(S.HARP)
    for b in range(1, S.BARS + 1):
        here = [n for n in tune if 4 * (b - 1) <= n["at"] < 4 * b and n["key"] % 12 in tones(b) and n["key"] <= 83]
        if not here or b % 4 == 0:                                    # every fourth bar it breathes
            continue
        n = max(here, key=lambda n: (n["long"], n["v"]))
        if far and far[-1][2] == n["key"]:
            continue
        far.append((n["at"] * song.BEAT + .2 + h.wander("far", .1), 3.2, n["key"], 44 + h.wander("fv", 4), {"release": 2.0}))
    return {"cellos low": low, "vibraphone-bowed": far}


ALONE_TRACKS = {
    "cellos low": dict(level=-32, eq=[("cut", 60), ("high", 1500, -7)], sends={"hall": -6}, width=.8),
    "vibraphone-bowed": dict(level=-32, pan=.1, eq=[("cut", 250), ("high", 3500, -4)], sends={"hall": -1}, width=1.0),
}
TRACKS = {
    "cellos": dict(level=-30, pan=-.15, eq=[("cut", 120), ("high", 1800, -7)], sends={"hall": -5}, width=1.0),
    "violas": dict(level=-30, pan=.15, eq=[("cut", 170), ("high", 2000, -7)], sends={"hall": -4}, width=1.0),
    "vibraphone-bowed": dict(level=-36, eq=[("cut", 250), ("high", 3500, -4)], sends={"hall": -3}, width=.9),
}


def stretches(x):
    """LUFS of 3-second stretches, ten a second."""
    from scipy.signal import lfilter
    import pyloudnorm
    y = x
    for f in pyloudnorm.Meter(mix.SR)._filters.values():
        y = lfilter(f.b, f.a, y, axis=0)
    p, k = np.concatenate([[0], np.cumsum((y ** 2).sum(1))]), 3 * mix.SR
    i = np.arange(0, len(x) - k, 4800)
    return -.691 + 10 * np.log10((p[i + k] - p[i]) / k + 1e-12)


def loud(x):
    """Where it is loudest: the upper 5 %."""
    return np.percentile(stretches(x), 95)


def steady(x, much=.8):
    """A slow hand on the fader: chords with more bows, or on a better string, don't stick out. Round the loop, so that it still joins."""
    n = len(x)
    v = stretches(np.concatenate([x, x[:3 * mix.SR + 4800]]))
    middle = (np.arange(len(v)) * 4800 + 1.5 * mix.SR) % n
    order = np.argsort(middle)
    return x * 10 ** (-much * (np.interp(np.arange(n), middle[order], v[order], period=n) - np.median(v)) / 20)[:, None]


def bed(parts, tracks):
    p = song.Hands()
    for name, notes in parts.items():
        p.part(name, name.split()[0], notes, [])
    return steady(mix.mix(p, tracks, None, None, True, song.dry(p), loudness=0, ceiling=60, tone=song.MASTER["tone"])[0])


if __name__ == "__main__":
    out = os.path.join(HERE, "out", "stems")
    tune = loud(sf.read(os.path.join(out, "vibraphone.wav"))[0])
    whole, more = bed(held(), TRACKS), bed(alone(), ALONE_TRACKS)
    t = np.arange(len(whole)) / mix.SR / (4 * song.BEAT) + 1
    whole = whole * 10 ** (np.interp(t, *zip(*SHAPE)) / 20)[:, None]
    more = more * 10 ** ((loud(whole) - 1 - loud(more)) / 20)
    gain = 10 ** ((tune - ALONE - loud(whole + more)) / 20)
    whole, more = whole * gain, more * gain
    for name, x in (("ambience", whole), ("ambience-alone", more)):
        sf.write(os.path.join(out, name + ".wav"), x, mix.SR, subtype="FLOAT")
    text = f"tune {tune:.1f}; ambience as written {loud(whole):.1f}, what joins it {loud(more):.1f}, both {loud(whole + more):.1f} LUFS where they are loudest. " + \
           ", ".join(f"{k}: {tune - v - loud(whole):+.1f} dB" for k, v in LEVELS.items())
    open(os.path.join(HERE, "out", "ambience.txt"), "w").write(text + "\n")
    print(text)
    n = int(4 * song.BEAT * mix.SR)
    for name, x in (("ambience", whole), ("both", whole + more)):
        print(name, "bars:", " ".join(f"{20 * np.log10(np.sqrt((x[i * n: (i + 1) * n] ** 2).mean()) + 1e-9):.0f}" for i in range(S.BARS)))
    for i, notes in [*held().items(), *alone().items()]:
        print(i, " ".join(f"{int(a / song.BEAT / 4) + 1}:{'C C# D D# E F F# G G# A A# B'.split()[k % 12]}{k // 12 - 1}x{l / song.BEAT / 4:.1f}" for a, l, k, *_ in notes))
