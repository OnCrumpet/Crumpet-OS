"""What is played between two moments of the home screen, instead of fading: endings, and a line that leads back in.

  python songs/home-music/transitions.py          after song.py; writes out/transitions/. Its transitions.json is home/music/changes/changes.json. With "opening": only that

A game can't know when somebody presses a button, so nothing here belongs to one place in the piece. What is needed at a bar line depends only on
the chord of that bar and on the next one, and the 40 bars have 24 such pairs.

ENDINGS   for each pair two bars, then room to ring: the tune's last sentence, which comes to rest on the second chord, and what the band does
          under it: the brushes put their hands down, the bass and the guitar play one long note each, and the harp says goodbye last.
          end-tune (vibraphone), end-kalimba (the same on the thumb piano), end-guitar (guitar and harp), end-bass, end-brushes (end-low has both, for the page):
          separate, because in Settings the bass plays on, and after a minute alone the guitar stays.
RISE      for each bar eight eighths of the harp that climb to where the tune comes in with the next bar. The player starts it at the next eighth,
          wherever that is in the bar: so the answer to a key press comes within a third of a second, and it is a pickup from any place.
          It is played from single notes (harp-notes), because it may start anywhere.
FALL      for each eighth two notes of the harp, the second lower: the answer to a key press after which players leave, while the bar runs out.
BRIDGES   one bar (two in three-four) into each sister piece. After the ending the beat rests, and the harp counts in the new speed over a held chord
          that belongs to both keys. So it fits after every ending. bridge-<name>
"""
import json
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(os.path.dirname(HERE)), os.path.join(os.path.dirname(HERE), "family")]
import score as S                                                     # noqa: E402
import song                                                           # noqa: E402
from studio import hands, mix                                         # noqa: E402

SR = mix.SR
OUT = os.path.join(HERE, "out", "transitions")
PRE = .15                                                             # seconds in a file before its first beat
RINGS = 7.6                                                           # and how long it is from there

# (this bar, the next one): the tune's last sentence | where it rests. Mostly by step, and never a half step from the guitar's strings.
LAST = {
    "Bmaj9, G#m7": "0 F#5 62 1.5, 1.5 D#5 50 .5, 2 C#5 58 2 | B4 F#4", "G#m7, Emaj9": "0 D#5 60 1, 1 F#5 64 1, 2 D#5 54 2 | B4 G#4",
    "Emaj9, Em69": "0 D#5 62 1.5, 1.5 B4 50 .5, 2 C#5 58 2 | B4 G4", "Em69, D#m7": "0 G4 52 1, 1 B4 58 1, 2 C#5 56 2 | A#4 F#4",
    "D#m7, G#m7": "0 C#5 60 1.5, 1.5 A#4 48 .5, 2 C#5 58 2 | B4 F#4", "G#m7, C#m9": "0 D#5 60 1, 1 F#5 66 1, 2 D#5 56 2 | C#5 G#4",
    "C#m9, F#13": "0 E5 66 1.5, 1.5 D#5 52 .5, 2 B4 56 2 | A#4 E4", "F#13, Bmaj9": "0 A#4 52 1, 1 C#5 60 1, 2 E5 60 2 | D#5 F#4",
    "C#m9 F#13, B69": "0 E5 66 1.5, 1.5 D#5 52 .5, 2 C#5 58 1, 3 A#4 50 1 | B4 F#4", "B69, G#m7": "0 D#5 60 1, 1 F#5 62 1, 2 C#5 54 2 | B4 F#4",
    "G#m7, D#m7": "0 D#5 60 1.5, 1.5 F#5 52 .5, 2 B4 56 2 | A#4 F#4", "D#m7, Emaj9": "0 A#4 52 1, 1 C#5 60 1, 2 D#5 58 2 | B4 G#4",
    "Emaj9, B/D#": "0 G#4 52 1, 1 B4 58 1, 2 E5 60 2 | D#5 F#4", "B/D#, G#m7": "0 F#5 62 1.5, 1.5 D#5 50 .5, 2 C#5 56 2 | B4 F#4",
    "G#m7, C#9": "0 F#5 64 1, 1 D#5 56 1, 2 B4 54 2 | C#5 G#4", "C#9, C#m9": "0 G#5 66 1.5, 1.5 F5 52 .5, 2 D#5 56 2 | E5 G#4",
    "C#m9, F#9sus": "0 E5 64 1.5, 1.5 D#5 52 .5, 2 C#5 56 2 | B4 E4", "F#9sus, Bmaj9": "0 B4 52 1, 1 C#5 58 1, 2 E5 60 2 | D#5 F#4",
    "B69, Emaj9": "0 D#5 60 1.5, 1.5 F#5 52 .5, 2 C#5 56 2 | B4 G#4", "Emaj9, D#m7": "0 D#5 60 1, 1 G#5 62 1, 2 B4 54 2 | A#4 F#4",
    "D#m7, C#m9": "0 A#4 52 1, 1 C#5 58 1, 2 D#5 58 2 | C#5 G#4", "C#m9, Bmaj9": "0 G#4 50 1, 1 C#5 58 1, 2 E5 62 2 | D#5 F#4",
    "Bmaj9, Emaj9": "0 F#5 62 1.5, 1.5 D#5 50 .5, 2 C#5 56 2 | B4 G#4", "Em69, C#m9": "0 G4 50 1, 1 B4 58 1, 2 E5 58 2 | C#5 G#4"}
# Three notes of the harp, after everybody: they open upwards, over the chord that stays.
GOODBYE = {"G#m7": "D#5 F#5 B5", "Emaj9": "F#5 G#5 B5", "Em69": "E5 F#5 B5", "D#m7": "C#5 F#5 A#5", "C#m9": "E5 G#5 B5", "F#13": "C#5 F#5 G#5", "Bmaj9": "F#5 A#5 C#6",
           "B69": "F#5 G#5 C#6", "B/D#": "D#5 F#5 B5", "C#9": "D#5 G#5 B5", "F#9sus": "E5 G#5 B5"}
ROOT = {"B": "B2", "G": "G#2", "E": "E2", "D": "D#2", "C": "C#2", "F": "F#2"}


def low(chord):
    return S.key("D#2" if chord == "B/D#" else ROOT[chord[0]])


def pair(b):
    """b from 0."""
    return " ".join(S.CHORDS[b]) + ", " + S.CHORDS[(b + 1) % S.BARS][0]


def rise(b):
    """Keys for the eight eighths of bar b (from 0): up through the chord, to one step below the tune's next entry."""
    after = [S.key(n) for n in S.GUITAR[S.CHORDS[(b + 1) % 40][0]].split()]
    tune = [n for n in S.read(S.TUNE) if n["at"] == (b + 1) % 40 * 4]
    goal = max(n["key"] for n in tune) if tune else after[-1] + 12
    out = []
    for e in range(7, -1, -1):
        c = song.tones(b * 4 + e / 2)
        k = (out[-1] if out else goal) - 1
        while k % 12 not in c:
            k -= 1
        out.append(k)
    return out[::-1]


def fall(b):
    """For each eighth of bar b two keys: what the harp says there, and an eighth later."""
    out = []
    for e in range(8):
        one = max(k for k in range(61, 74) if k % 12 in song.tones(b * 4 + e / 2))
        out.append([one, max(k for k in range(56, one - 1) if k % 12 in song.tones((b * 4 + (e + 1) / 2) % 160))])
    return out


# speed, beats in a bar, bars, bass, held strings, harp in eighths. E and B major share the chord that is held: F#9sus is the second chord of E and the
# fifth of B, B9sus the fifth of E. The harp ends a step or a small leap from the sister's first note.
BRIDGES = {
    "hopeful-nostalgic": (78, 4, 1, "B2", "F#3 C#4 E4", "F#4 A4 C#5 E5 F#5 E5 C#5 A4"),
    "playful-calm": (96, 3, 2, "F#2", "E3 B3 C#4", "C#4 E4 F#4 G#4 B4 C#5 E5 C#5 B4 G#4 F#4 C#5"),
    "cosy-curious": (72, 4, 1, "F#2", "E3 B3 C#4", "C#4 E4 F#4 G#4 B4 C#5 G#4 F#4"),
}


def bridge(tempo, beats, bars, low_note, strings, line):
    p = song.Hands()
    beat = 60 / tempo
    p.bars, p.seconds = bars, bars * beats * beat
    p._at = np.arange(bars * beats + 1) * beat
    n = len(line.split())
    harp = [(i / 2 * beat + (.004 if i % 2 else 0), 2.2, S.key(k), 50 + round(14 * np.sin(np.pi * (i + 1) / n)) - 5 * (i % 2), {"release": .8}) for i, k in enumerate(line.split())]
    p.part("harp", "harp", harp, [])
    p.part("bass", "bass-soft", [(0, p.seconds - .12, S.key(low_note), 56, {"release": .3})], [])
    p.part("violas", "violas", [(.04 * i, p.seconds + .1, S.key(k), 44, {"attack": .7, "release": 1.4}) for i, k in enumerate(strings.split())], [])
    return song.dry(p)


# The opening: eight bars before bar 1, over the chords of bars 33 to 40, so that the loop's own ambience is already under it and any
# change of moment still finds the harmony it expects. Nobody comes in together: strings, harp (three rising notes), guitar in bar 3, vibraphone with
# a first hint of the tune and the bass in bar 5, brushes in bar 6. The harp climbs through bar 8 to the D#5 with which the tune begins.
OPENING = dict(
    harp={1: "2 G#4 36, 3 B4 40", 2: "0 C#5 48", 3: "2 B4 38, 3 D#5 44", 4: "0 F#5 50", 6: "2.5 E5 36, 3 B5 44", 8: "1 G#3 38, 1.5 B3 40, 2 C#4 44, 2.5 E4 46, 3 G#4 52, 3.5 C#5 56"},
    vibraphone={5: "0 D#5 50 1.5, 1.5 F#5 42 .5, 2 G#5 54 2", 6: "0 C#5 48 1.5, 1.5 B4 40 .5, 2 G4 44 2", 7: "0 G#4 44 1.5, 1.5 B4 44 .5, 2 D#5 54 2", 8: "0 C#5 54 3.6"},
    bass={5: "0 E2 52 3.8", 6: "0 E2 54 3.3, 3.5 D2 42 .5", 7: "0 C#2 62 1.9, 2 G#2 54 1.8", 8: "0 F#2 62 3.2, 3.5 A#2 48 .5"},
    # beat, strings, strength, spread
    guitar={3: [(0, (0, 1, 2, 3), 40, .045)], 4: [(0, (0, 1, 2, 3), 43, .04), (2.5, (1, 2), 32, .012)], 5: [(0, (0, 1, 2, 3), 47, .02), (1.5, (2, 3), 35, .01), (2.5, (1, 2), 37, .012)],
            6: [(0, (0, 1, 2, 3), 47, .02), (1.5, (2, 3), 36, .01), (2.5, (1, 2), 38, .012)], 7: [(0, (0, 1, 2, 3), 51, .018), (1.5, (2, 3), 40, .01), (2, (0, 1, 2), 45, .014), (3.5, (2, 3), 38, .01)],
            8: [(0, (0, 1, 2, 3), 52, .03), (1.5, (2, 3), 40, .01)]})


def opening():
    """The players of the opening. Its ambience is the loop's."""
    kept = S.CHORDS[:]
    S.CHORDS[:] = kept[32:40] + [kept[0]]
    S.BARS, song.END = 9, 36
    note = lambda b, x, late=0: dict(at=(b - 1) * 4 + float(x[0]), key=S.key(x[1]), v=float(x[2]), long=float(x[3]) if len(x) > 3 else 6, late=late / 1000, slide=False)   # noqa: E731
    line = lambda name: [note(b, x.split()) for b, t in OPENING[name].items() for x in t.split(", ")]   # noqa: E731
    harp, tune, low_notes = line("harp"), line("vibraphone"), line("bass")
    band = [n for b, strokes in OPENING["guitar"].items() for q, which, v, spread in strokes for n in S.strum((b - 1) * 4 + q, which, v, spread)]
    sweeps = [dict(at=20 + q, key=60 + q % 2, v=(30 + 3 * q) * (1 if q % 2 else 1.15), long=.9, late=0, slide=False) for q in range(12)]
    taps = [dict(at=a, key=38, v=v, long=.5, late=.004, slide=False) for a, v in ((25, 26), (27, 30), (29, 32), (31, 34))]
    p = song.Hands()
    p.bars, p.seconds = 9, song.END * song.BEAT
    p._at = np.arange(song.END + 1) * song.BEAT
    low_hand = hands.bass(song.played(low_notes, "joined"), {})
    p.part("bass", "bass-soft", low_hand[0], low_notes, [("bass-soft", *low_hand)])
    strings, bends, _ = hands.guitar(band, lambda at: at * song.BEAT, song.changes)
    p.part("guitar", "guitar-archtop", sum(strings.values(), []), band, [("guitar-archtop", strings[s], bends[s]) for s in strings])
    p.part("vibraphone", "vibraphone", hands.play("mallets", song.played(tune, "pedal")), tune)
    p.part("harp", "harp", hands.play("harp", song.played(harp, "pedal")), harp)
    p.part("brushes", "drums-brushes", hands.play("brushes", song.played(taps, "")), taps)
    p.part("sweeps", "drums-brushes", hands.play("sweeps", song.played(sweeps, "")), sweeps)
    sound = song.dry(p)[0]
    S.CHORDS[:] = kept
    S.BARS, song.END = 40, 160
    return sound


def endings(names):
    """All of them in one row, four bars each, as a piece like song.piece()."""
    rows = [(k.split(", ")[0].split(), k.split(", ")[1]) for k in names]
    kept = S.CHORDS[:]
    S.CHORDS[:] = [c for a, b in rows for c in (a, [b], [b], [b])]
    S.BARS, song.END = len(S.CHORDS), len(S.CHORDS) * 4
    tune, band, low_notes, harp, taps, sweeps = [], [], [], [], [], []
    note = lambda at, k, v, long, late=0, **more: dict(at=at, key=k, v=v, long=long, late=late / 1000, slide=False, **more)   # noqa: E731
    for i, (name, (a, b)) in enumerate(zip(names, rows)):
        t = 16 * i
        first, rest = LAST[name].split(" | ")
        tune += [note(t + float(q), S.key(n), float(v), float(l), 8 * (q == "0")) for q, n, v, l in (x.split() for x in first.split(", "))]
        top, under = (S.key(n) for n in rest.split())
        tune += [note(t + 4, under, 40, 8), note(t + 4, top, 56, 8, 16)]
        all4 = (0, 1, 2, 3)
        band += S.strum(t, all4, 56, .018) + S.strum(t + 2, all4 if len(a) > 1 else (1, 2), 50 if len(a) > 1 else 40, .012) + S.strum(t + 4, all4, 47, .042)
        low_notes += [note(t, low(a[0]), 68, 1.9 if len(a) > 1 else 3.7), note(t + 4, low(b), 58, 6)] + ([note(t + 2, low(a[1]), 60, 1.9)] if len(a) > 1 else [])
        harp += [note(t + 4 + q, S.key(n), v, 8, l) for q, n, v, l in zip((1.5, 2, 3), GOODBYE[b].split(), (38, 42, 50), (0, 0, 14))]
        sweeps += [note(t + q, 60 + q % 2, v, .9) for q, v in enumerate((66, 50, 42, 30))]
        taps += [note(t + 1, 38, 32, .5, 4), note(t + 2.5, 40, 24, .5), note(t + 4, 40, 26, .5, 6)]
    p = song.Hands()
    p.bars, p.seconds = S.BARS, song.END * song.BEAT
    p._at = np.arange(song.END + 1) * song.BEAT
    bass, rock = hands.bass(song.played(low_notes, "joined"), {})
    p.part("bass", "bass-soft", bass, low_notes, [("bass-soft", bass, rock)])
    strings, bends, thumps = hands.guitar(band, lambda at: at * song.BEAT, song.changes)
    p.part("guitar", "guitar-archtop", sum(strings.values(), []), [dict(n, late=.005) for n in band], [("guitar-archtop", strings[s], bends[s]) for s in strings])
    p.part("vibraphone", "vibraphone", hands.play("mallets", song.played(tune, "pedal")), tune)
    p.part("kalimba", "kalimba", song.gently(hands.play("thumbs", song.played(tune, "ring"))), tune)
    p.part("harp", "harp", hands.play("harp", song.played(harp, "ring")), harp)
    p.part("brushes", "drums-brushes", hands.play("brushes", song.played(taps, "")), taps)
    p.part("sweeps", "drums-brushes", hands.play("sweeps", song.played(sweeps, "")), sweeps)
    sound = song.dry(p)
    S.CHORDS[:] = kept
    S.BARS, song.END = 40, 160
    return p, sound


def single(keys):
    """Harp notes, one every four seconds."""
    p = song.Hands()
    p.seconds = 4.0 * len(keys)
    p.bars = int(np.ceil(p.seconds / song.BEAT / 4))
    p._at = np.arange(p.bars * 4 + 1) * song.BEAT
    notes = [(4.0 * i, 3.0, k, 56, {"release": .9}) for i, k in enumerate(keys)]
    p.part("harp", "harp", notes, [])
    return song.dry(p)


def desk(sound, name, home, gain):
    """Through the same channel as in the piece, as loud as there: the level is taken from the piece, not from these few notes."""
    t, was = song.TRACKS[name], mix.level_of
    x = mix.eq(np.asarray(home, float), t.get("eq", ()))
    if t.get("squeeze"):
        x = x * mix.squeezed(x, **t["squeeze"])[:, None]
    level = was(x)
    mix.level_of = lambda _: level
    try:
        y = mix.strip(sound, t)
    finally:
        mix.level_of = was
    y = y + sum(mix.in_room(y * mix.db(g), r) for r, g in t.get("sends", {}).items())
    return mix.eq(y, song.MASTER["tone"]) * gain


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    home = np.load(os.path.join(HERE, "out", "dry.npz"))
    # What the master did to the piece, read from one of its stems.
    lead, n = int(mix.LEAD * SR), int(20 * SR)
    v = desk(home["vibraphone"], "vibraphone", home["vibraphone"], 1.0)[lead:][n: 2 * n]
    w = sf.read(os.path.join(HERE, "out", "stems", "vibraphone.wav"))[0][n: 2 * n]
    gain = float((v * w).sum() / (v * v).sum())
    print(f"the piece's gain {20 * np.log10(gain):.2f} dB, what is left {20 * np.log10(np.std(w - v * gain) / np.std(w)):.0f} dB")
    got = opening()
    long = 32 * song.BEAT
    x = sum(desk(y, k, home[k], gain) for k, y in got.items())[lead - int(PRE * SR):][: int((PRE + long + 2.4) * SR)]
    m = int(2.2 * SR)
    x[-m:] *= (np.cos(np.linspace(0, np.pi, m)) / 2 + .5)[:, None]
    sf.write(os.path.join(OUT, "opening.wav"), x, SR, subtype="FLOAT")
    print("opening, dB for each bar:", " ".join(f"{20 * np.log10(np.sqrt((x[int((PRE + i * 4 * song.BEAT) * SR): int((PRE + (i + 1) * 4 * song.BEAT) * SR)] ** 2).mean()) + 1e-9):.0f}" for i in range(8)))
    if sys.argv[1:] == ["opening"]:
        sys.exit()
    names = list(LAST)
    assert {pair(b) for b in range(40)} == set(names)
    lines, falls = [rise(b) for b in range(40)], [fall(b) for b in range(40)]
    keys = sorted({k for r in lines for k in r} | {k for f in falls for two in f for k in two})
    p, (sound, _, _) = endings(names)
    done = {k: desk(x, k, home[k], gain) for k, x in sound.items()}
    files = {"end-tune": done["vibraphone"], "end-kalimba": done["kalimba"], "end-guitar": done["guitar"] + done["harp"], "end-low": done["bass"] + done["brushes"] + done["sweeps"],
             "end-bass": done["bass"], "end-brushes": done["brushes"] + done["sweeps"]}
    size, bar = int((PRE + RINGS) * SR), 4 * song.BEAT
    out = np.ones(size)
    m = int(2.2 * SR)
    out[-m:] = np.cos(np.linspace(0, np.pi, m)) / 2 + .5
    for name, x in files.items():
        cut = [x[(a := lead + round(4 * i * bar * SR) - int(PRE * SR)): a + size] * out[:, None] for i in range(len(names))]
        sf.write(os.path.join(OUT, name + ".wav"), np.concatenate(cut), SR, subtype="FLOAT")
    x = desk(single(keys)[0]["harp"], "harp", home["harp"], gain)
    m = int(.8 * SR)
    fade = np.ones(int(3.2 * SR))
    fade[-m:] = np.cos(np.linspace(0, np.pi, m)) / 2 + .5
    sf.write(os.path.join(OUT, "harp-notes.wav"), np.concatenate([x[(a := lead + 4 * i * SR - int(.02 * SR)): a + len(fade)] * fade[:, None] for i in range(len(keys))]), SR, subtype="FLOAT")
    json.dump(dict(pre=PRE, each=PRE + RINGS, slot=[names.index(pair(b)) for b in range(40)], names=names, notes=dict(pre=.02, each=3.2, keys=keys), rise=lines, fall=falls, bridges={k: dict(seconds=round(60 / t * q * n, 5)) for k, (t, q, n, *_) in BRIDGES.items()}), open(os.path.join(OUT, "transitions.json"), "w"))
    import family as F
    song.TRACKS["violas"] = F.BED["violas"]
    for name, of in BRIDGES.items():
        got = bridge(*of)[0]
        x = sum(desk(y, k, home[k] if k in home else y, gain) for k, y in got.items())[lead - int(PRE * SR):]
        long = 60 / of[0] * of[1] * of[2]
        x = x[: int((PRE + long + 2.2) * SR)]
        m = int(2.2 * SR)
        x[-m:] *= (np.cos(np.linspace(0, np.pi, m)) / 2 + .5)[:, None]
        sf.write(os.path.join(OUT, f"bridge-{name}.wav"), x, SR, subtype="FLOAT")
        print(name, {k: round(20 * np.log10(np.abs(y).max() + 1e-9), 1) for k, y in got.items()}, f"mix peak {20 * np.log10(np.abs(x).max()):.1f} dB")
    print({k: f"{20 * np.log10(np.abs(v).max()):.1f} dB" for k, v in files.items()}, len(keys), "harp notes")
    N = "C C# D D# E F F# G G# A A# B".split()
    for b in (0, 3, 15, 39):
        print([[N[k % 12] + str(k // 12 - 1) for k in two] for two in falls[b]])
        print(b + 1, S.CHORDS[b], [N[k % 12] + str(k // 12 - 1) for k in lines[b]])
