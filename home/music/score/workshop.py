"""The layer of the Settings: a quiet machine that somebody is adjusting. Ambient, slightly futuristic, and it should encourage people
to tinker. The first version had short bleeps and ticks and was dropped, because it sounded like somebody moving through the settings and would clash
with the sounds of the buttons. So here nothing is short, nothing begins suddenly, and nothing lies where the button sounds are:

                button sounds, when this was written        this layer
  begins in     .003 s                                      .2 s or more
  lasts         .05 to .13 s                                2 beats to 2 bars
  pitch         mostly 494 to 988 Hz                        its strongest tones under 450 Hz

  python songs/home-music/workshop.py            after song.py and ambience.py; adds out/stems/workshop.wav

Made here from sine and saw waves, no recording. It runs round the same 40 bars and chords as everything else.
  the engine    the guitar's four strings as a soft analogue chord, two voices a little out of tune with each other. It swells and sinks at 3 + 3 + 2 eighths:
                a machine that runs by itself, felt more than heard.
  the voice     one long line that glides from note to note without a new start: three rising notes in two bars, the shape that all of Crumpet's chimes
                have, and then it stays and thinks. An echo of three quarters of a beat widens it.
  the knob      how bright both are is turned by hand: a little every two bars, held, turned back. This is the tinkerer.
  the current   a breath of tuned air far behind, that wanders from side to side.
In the Settings it stands where tune, guitar, harp and brushes were; the double bass keeps the beat. Words are read there, so it stays 9 dB under the tune.
"""
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(os.path.dirname(HERE))]
import ambience as A                                                  # noqa: E402
import score as S                                                     # noqa: E402
import song                                                           # noqa: E402
from studio import mix                                                # noqa: E402

SR, BEAT = mix.SR, song.BEAT
N = round(160 * BEAT * SR)
UNDER = 9                                                             # dB under the tune, both where they are loudest
# How far the knob is open, for each two bars: one arc over the first half, a smaller one over the second.
KNOB = (.3, .35, .45, .5, .62, .62, .5, .4, .55, .7, .85, .6, .35, .4, .5, .5, .3, .3, .42, .36)
hz = lambda k: 440 * 2 ** ((k - 69) / 12)                             # noqa: E731


def put(out, at, x):
    """Into the loop, round its end."""
    i = (round(at * SR) + np.arange(len(x))) % N
    np.add.at(out, i, x)


def around(f, x):
    """A filter that has already heard the end of the loop when it begins."""
    k = 4 * SR
    return f(np.concatenate([x[-k:], x]))[k:]


def knob():
    """How far it is open at every moment: it turns within a beat and a half, and holds."""
    at = np.concatenate([[p, p + 1.5 * BEAT] for p in np.arange(20) * 8 * BEAT])
    value = np.concatenate([[KNOB[i - 1], KNOB[i]] for i in range(20)])
    return np.interp(np.arange(N) / SR, at, value)


def opened(x, dark, bright):
    """Through a low-pass that follows the knob: a dark and a bright copy, mixed by it."""
    k = knob()[:, None]
    low = lambda f: around(lambda y: sosfilt(butter(2, f, fs=SR, output="sos"), y, axis=0), x)   # noqa: E731
    return low(dark) * (1 - k) + low(bright) * k


def swells():
    """3 + 3 + 2 eighths as round hills, never as strokes."""
    t = np.arange(N) / SR / BEAT % 4
    out = np.zeros(N)
    for start, long, high in ((0, 1.5, 1), (1.5, 1.5, .75), (3, 1, .55)):
        out += high * np.sin(np.pi * np.clip((t - start) / long, 0, 1)) ** 2
    return out


def engine():
    out = np.zeros((N, 2))
    for b, chords in enumerate(S.CHORDS):
        for i, c in enumerate(chords):
            long = 4 / len(chords) * BEAT
            t = np.arange(int((long + 1.3) * SR)) / SR
            shape = np.sin(np.pi / 2 * np.minimum(1, t / .9)) * np.cos(np.pi / 2 * np.clip((t - long) / 1.2, 0, 1))
            y = np.zeros((len(t), 2))
            for s, n in enumerate(S.GUITAR[c].split()):
                f = hz(S.key(n))
                for j, d in enumerate((-.0022, .0022)):
                    turn = f * (1 + d) * t + .13 * (s + 3 * j)
                    y[:, j] += sum(np.sin(2 * np.pi * h * turn) / h ** 1.4 for h in range(1, 9))
            put(out, (b * 4 + i * 4 / len(chords)) * BEAT, y * shape[:, None])
    return opened(out, 380, 1500) * (.55 + .6 * swells())[:, None]


def line():
    """[(beat, key)]: where the voice goes. In two bars it climbs three notes of the chords, close by, between G 3 and G sharp 4."""
    out = []
    for b in range(0, 40, 2):
        k = None
        for q in (0, 1.5, 4):                                         # the third one waits for the next bar and stays
            tones = song.tones(b * 4 + q)
            least = 55 + b // 2 % 3 * 2 if k is None else k + 2
            k = next(n for n in range(least, 90) if n % 12 in tones)
            out.append((b * 4 + q, k))
    return out


def voice():
    notes, t = line(), np.arange(N) / SR
    pitch, last = np.zeros(N), notes[-1][1]
    for (at, k), nxt in zip(notes, notes[1:] + [(160, None)]):
        a, e = round(at * BEAT * SR), min(N, round(nxt[0] * BEAT * SR))
        pitch[a:e] = last + (k - last) * (.5 - .5 * np.cos(np.pi * np.minimum(1, np.arange(e - a) / (.22 * SR))))
        last = k
    shiver = 2 * np.pi * t * SR / N                                   # goes round a whole number of times
    f = hz(pitch + .07 * np.sin(490 * shiver) * (.5 + .5 * np.sin(20 * shiver)))
    sides = []
    for d in (-.0016, .0016):
        turn = np.cumsum(f * (1 + d)) / SR
        turn += (round(turn[-1]) - turn[-1]) * np.arange(N) / N       # whole turns, so that the loop has no step
        sides.append(sum(np.sin(2 * np.pi * h * turn) / h ** 2 * (1 if h % 2 else .5) for h in range(1, 8)))
    swell = np.interp(t / BEAT % 8, (0, 1, 2.5, 4.6, 6.2, 8), (.15, .6, .8, 1, .75, .15))   # breathes in with the climb, out over the long note
    y = opened(np.stack(sides, 1) * swell[:, None], 420, 1500)
    echo, wet = y, np.zeros_like(y)
    for i in range(1, 5):
        echo = around(lambda x: sosfilt(butter(1, 1500, fs=SR, output="sos"), x, axis=0), np.roll(echo, round(.75 * BEAT * SR), 0)) * .5
        wet += echo[:, ::-1] * [1, .4] if i % 2 else echo * [.4, 1]
    return y + .9 * wet


def current():
    out, noise = np.zeros((N, 2)), np.random.default_rng(41).normal(0, 1, (N, 2))
    for f, turns in ((hz(78), 5), (hz(83), 7)):                       # F sharp and B, in every chord or beside it
        y = around(lambda x: sosfilt(butter(1, (f * .985, f * 1.015), "band", fs=SR, output="sos"), x, axis=0), noise)
        a = np.pi / 4 * (1 + .8 * np.sin(2 * np.pi * turns * np.arange(N) / N + turns))
        out += y / y.std() * np.stack([np.cos(a), np.sin(a)], 1)
    return out * (.4 + .6 * knob())[:, None]


if __name__ == "__main__":
    out = os.path.join(HERE, "out", "stems")
    tune = A.loud(sf.read(os.path.join(out, "vibraphone.wav"))[0])
    parts = {"engine": (engine(), 0, "studio", -8), "voice": (voice(), -1.5, "hall", -6), "current": (current(), -17, "hall", -6)}
    whole = 0
    for name, (x, level, room, send) in parts.items():
        x = around(lambda y: mix.eq(y, [("cut", 130), ("high", 3000, -4)]), x)
        x = x * mix.db(level - A.loud(x))
        long = np.concatenate([x[-6 * SR:], x])
        whole = whole + x + mix.in_room(long * mix.db(send), room)[6 * SR:][:N]
        print(name, f"{A.loud(x):.1f}")
    whole = whole * mix.db(tune - UNDER - A.loud(whole))
    sf.write(os.path.join(out, "workshop.wav"), whole, SR, subtype="FLOAT")
    n = round(4 * BEAT * SR)
    print(f"tune {tune:.1f}, workshop {A.loud(whole):.1f} LUFS, peak {20 * np.log10(abs(whole).max()):.1f} dB; join {abs(whole[0] - whole[-1]).max():.1e}, usual big step "
          f"{np.percentile(abs(np.diff(whole, axis=0)), 99.9):.1e}; bars: " + " ".join(f"{20 * np.log10(np.sqrt((whole[i * n: (i + 1) * n] ** 2).mean())):.0f}" for i in range(40)))
    print("voice", line())
