"""The hands between a score and the instruments: what makes a stroke a person's. The next piece starts from this.

    p.part("guitar", GUITAR, "guitar-archtop", "chords", hands="guitar")
    p.part("bass", BASS, "bass-soft", "bass", hands=dict(kind="bass", slides={(9, 0): -2}))

kind: "guitar", "bass", "mallets" (vibraphone, marimba), "thumbs" (thumb piano), "harp", "bells" (something even in the background), "brushes",
"sweeps" (the long brush strokes). An instrument that has none plays as perform.py alone says. More for a guitar or a bass:
slides={(bar from 1, beat): half steps}   the chord or note slides in from there: -1 is a half step below
lifts=[(bar, beat), ...]                  (guitar) the hand lifts off early, with a soft muffled touch, so that the bar breathes
taps=[bar, ...]                           (guitar) a soft knock on the body just before that bar ends
eager=[bar, ...]                          (guitar) bars in which the hand is a little early, because the music climbs
seed=                                     another evening: the same habits, other small deviations

The score says what is meant. A hand does it nearly so, and always in its own way. How much, was measured in 60 recordings of six
guitarists in GuitarSet (Xi and others, 2018, CC BY 4.0, https://zenodo.org/records/3371780. No notes, sounds or rhythms
are taken from it):

                                        people        without     with hands
  strings of one strum differ by        4.2 dB        0.6 dB      3.0 dB    thumb and fingers have habits, and wander around them
  one string's share wanders by         3.5 dB        0.2 dB      2.5 dB    sometimes a string is only brushed
  gaps inside a strum uneven by         47 %          0 %         38 %      fingers don't arrive in line
  a strum takes                         18 ms         33 ms       14 ms     plucked chords are quick, only openings are slow
  strokes differ in strength by         5.6 dB        2.7 dB      4.7 dB    the arch of the phrase is larger, off-beats are lighter
  a string is off its pitch by          9 cents       0           3 cents   each string has its tuning, each fret its pressure
  strokes lie around the beat by        20 ms         -           10 ms     half of what people do, because the beat has to stay clear

Habits come first (the same finger is always the weaker one), then causes (after a rest the hand comes a little late, into a new
chord a little early), and only the rest wanders: slowly, from where it was. The amounts below
are the ones that were listened to and liked: change them only for a reason.

What is not measured: the other instruments. Their amounts are guesses, kept smaller than the guitar's.
"""
import numpy as np

PER_DB = 4.4                                                          # strength steps for one dB, measured on guitar, bass, vibraphone and harp


class Hand:
    def __init__(self, seed):
        self.rng, self.at = np.random.default_rng(seed), {}

    def wander(self, what, size, keep=.4):
        """Moves on from where it was the last time. size: how far it usually is from its habit."""
        x = keep * self.at.get(what, 0) + (1 - keep ** 2) ** .5 * self.rng.normal(0, size)
        self.at[what] = float(np.clip(x, -2.2 * size, 2.2 * size))
        return self.at[what]


# dB for the strings of a stroke, lowest first. Plucked: the thumb is sure, the first finger hides, the ring finger sings the top.
HABIT = {"pluck": (.5, -3.5, -1.5, 2.5), "brush": (-3, -1.5, 0, 2.5), "up": (-5, -3.5, -1, 1.5)}
ARRIVE = (-8, 0, 3, 1)                                                # ms: thumb first
TUNED = (-3.0, 2.0, -1.5, 3.0)                                        # cents


def _of(habit, string, count):
    """A habit is written for four strings; six share it out."""
    return habit[string] if count == 4 else float(np.interp(string / max(1, count - 1), (0, 1 / 3, 2 / 3, 1), habit))


def guitar(notes, when, changes, slides={}, lifts=(), eager=(), taps=(), seed=61, count=4, beats=4):
    """notes: dicts with at (beats from the start), key, v, string (0 the lowest), and for a chord stroke ("pluck", "brush", "up") and span (seconds
    from its first to its last string). when(at): seconds. changes(at): the beat at which the hand moves on.
    Returns ({string: notes}, {string: pitch curve}, dead strokes on keys 12 to 27 of guitar-archtop)."""
    h = Hand(seed)
    strokes = {}
    for n in notes:
        strokes.setdefault(n["at"], []).append(n)
    order = sorted(strokes)
    out, bends, dead = {s: [] for s in range(count)}, {s: [(0.0, 0.0)] for s in range(count)}, []
    for i, at in enumerate(order):
        group = sorted(strokes[at], key=lambda n: n["string"])
        nxt = order[i + 1] if i + 1 < len(order) else at + 2
        ago = at - order[i - 1] if i else 2
        bar, b = int(at // beats) + 1, at % beats
        kind = group[0].get("stroke", "pluck")
        mean = np.mean([n["v"] for n in group])
        # The whole stroke.
        louder = 1.4 * (mean - 50) / PER_DB + h.wander("stroke", 1.2) - (.8 if b % 1 else 0)
        late = 5 + h.wander("time", 6, .5) + (5 if ago >= 1.5 else 0) - (7 if b == beats - .5 else 0) - (3 if bar in eager else 0)
        # Its strings.
        n = len(group)
        if n == 1:
            come, level = [0.0], [h.wander(("alone", group[0]["string"]), 1.4)]
        else:
            level = [_of(HABIT[kind], g["string"], count) + h.wander(("share", g["string"]), 2.7, .3) for g in group]
            if n > 2 and h.rng.random() < .22:                       # an inner string is only brushed
                level[1 + int(h.rng.random() * (n - 2))] -= 6
            level = list(np.array(level) - np.mean(level))
            if kind == "pluck":
                come = [_of(ARRIVE, g["string"], count) + h.wander(("arrive", g["string"]), 5, .2) for g in group]
            else:
                gaps = np.exp(h.rng.normal(0, .5, n - 1))
                span = 1000 * group[0]["span"] * (.55 if group[0]["span"] > .06 else .75) + abs(h.wander("span", 4))
                come = np.concatenate([[0], np.cumsum(gaps) / gaps.sum() * span]) - .7 * span
                come = list(come if kind == "brush" else come[::-1])
        slide = slides.get((bar, b))
        lift = (bar, b) in lifts
        for g, c, d in zip(group, come, level):
            s = g["string"]
            start = when(at) + (late + c) / 1000
            again = next((a for a in order[i + 1:] if any(m["string"] == s for m in strokes[a])), at + 4)
            stop = when(min(again, changes(at))) + .012 * s + abs(h.wander(("off", s), .022))
            soft = .35
            if lift:                                                  # the fingers lift: short, but not cut
                stop = min(stop, when(nxt - .22 * (nxt - at)) + h.wander(("off", s), .02))
                soft = .22
            v = 46 + PER_DB * (louder + d)
            out[s].append((start, max(.08, stop - start), g["key"], float(np.clip(v, 14, 86)), {"release": soft}))
            tune = (_of(TUNED, s, count) + h.wander(("pitch", s), 2.5, .5)) / 100
            t = start - .03
            if slide and n > 2:
                bends[s] += [(t, slide + tune), (start + .045, slide + tune)] + [(start + .045 + .008 * q, tune + slide * (1 + np.cos(np.pi * q / 8)) / 2) for q in range(1, 9)]
            else:
                bends[s] += [(t, tune)]
            if stop - start > 1.1 and s == max(m["string"] for m in group) and (n == 1 or kind == "brush"):
                # A long top note is kept alive by the left hand: a slow, small vibrato that starts late.
                for q in np.arange(start + .4, stop, .02):
                    w = min(1, (q - start - .4) / .5)
                    bends[s].append((q, tune + .06 * w * np.sin(2 * np.pi * 4.8 * (q - start - .4))))
        if lift:
            dead.append((when(nxt - .22 * (nxt - at)) + .01, .15, int(18 + h.rng.integers(0, 4)), 30 + h.wander("dead", 5), {}))
    # The hand moving between far places taps very softly on the body, before a new part.
    for i, bar in enumerate(taps):
        dead.append((when(bar * beats - .3), .2, 24 + i % 4, 26 + h.wander("dead", 4), {}))
    return out, bends, sorted(dead, key=lambda n: n[:4])


def bass(sound, slides={}, seed=62, long_from=1.0):
    """A finger on a thick string: never quite in the same place, slides into the big notes, rocks the long ones. slides: {second: half steps}."""
    h, out, bends = Hand(seed), [], [(0.0, 0.0)]
    doors = {round(t, 3): s for t, s in slides.items()}
    for a, l, k, v, how in sound:
        start = a + (3 + h.wander("time", 3.5, .5)) / 1000
        v = 60 + 1.15 * (v - 60) + PER_DB * h.wander("v", 1.0)
        s = doors.get(round(a, 3))
        out.append((start, l, k, float(np.clip(v, 14, 112)), {**how, **({"slide": s} if s else {})}))
        tune = h.wander("pitch", 4, .4) / 100
        bends.append((start - .03, tune))
        if l > long_from:
            for q in np.arange(start + .5, start + l, .02):
                bends.append((q, tune + .05 * min(1, (q - start - .5) / .5) * np.sin(2 * np.pi * 4.3 * (q - start - .5))))
    return out, bends


def struck(sound, seed, ms=4.5, db=1.0, two=(0, -1.0), apart=6, swing=1.12):
    """Mallets, thumbs or fingers that take turns: one hand is a little weaker, two notes together are never quite together."""
    h, out, at, turn = Hand(seed), [], None, 0
    for a, l, k, v, how in sound:
        if at is None or a - at > .03:
            turn, off = turn + 1, h.wander("time", ms, .5)
        else:
            off = off + abs(h.wander("apart", apart, .2))
        at = a
        v = 56 + swing * (v - 56) + PER_DB * (two[turn % 2] + h.wander("v", db))
        out.append((a + off / 1000, l, k, float(np.clip(v, 12, 112)), how))
    return out


def brushed(sound, seed, ms, steps):
    """A wrist: each kind of stroke wanders a little in place and strength."""
    h = Hand(seed)
    return [(a + h.wander(("t", k), ms, .4) / 1000, l, k, float(np.clip(v + h.wander(("v", k), steps, .3), 10, 100)), how) for a, l, k, v, how in sound]


# What the players differ in. (function, seed, amounts)
KINDS = {
    "mallets": (struck, 64, {}), "thumbs": (struck, 65, dict(two=(0, -1.8))), "harp": (struck, 66, dict(ms=5, db=1.3, apart=5)),
    "bells": (struck, 69, dict(ms=2.5, db=.8, two=(0, -.7))), "brushes": (brushed, 67, dict(ms=5, steps=7)), "sweeps": (brushed, 68, dict(ms=14, steps=5)),
    "ghosts": (brushed, 63, dict(ms=4, steps=4)),
}
HAND_DB = -9                                                          # the muffled touches against the guitar's own strings


def play(kind, sound, seed=None):
    f, own, how = KINDS[kind]
    return f(sound, own if seed is None else seed, **how)


def voices(piece, name, sound):
    """For Piece.voices: [(instrument, notes, pitch curve, dB)] of a part with hands. sound: what perform.py made of its notes."""
    from . import perform
    p = piece.parts[name]
    how = dict(p["hands"])
    kind, inst = how.pop("kind"), p["instrument"]
    if kind == "bass":
        slides = {min((n[0] for n in sound), key=lambda a: abs(a - piece.when(b - 1, t))): s for (b, t), s in how.pop("slides", {}).items()}
        return [(inst, *bass(sound, slides, **how), 0)]
    if kind != "guitar":
        return [(inst, play(kind, sound, **how), (), 0)]
    # Which note is which string: perform.py's hand decides. The strength is what it gave the note.
    strong, notes, near = {}, [], 3.0
    for n in p["plain"]:
        strong[n[0], n[1], n[2]] = n[3]
    together = {}
    for bar, beat, k, length, mark in p["notes"]:
        together.setdefault((bar, beat), []).append((k, mark))
    for (bar, beat), ks in sorted(together.items()):
        where, near = perform.strings([k for k, _ in ks], near)
        m = perform.said(ks[0][1])
        step = m.get("up", m.get("down", 0)) / 1000
        stroke = "up" if "down" in m else "brush" if step >= .02 else "pluck"
        for k, _ in ks:
            notes.append(dict(at=bar * piece.beats + beat, key=k, v=strong[bar, beat, k], string=5 - where[k], stroke=stroke, span=step * (len(ks) - 1)))
    spots = [(b - 1) * piece.beats + t for b, t in piece.changes] if piece.changes is not None else [b * piece.beats for b in range(piece.bars + 1)]
    end = piece.bars * piece.beats
    strings, bends, dead = guitar(notes, piece._late, lambda at: min((t for t in [*spots, end] if t > at + .01), default=end), count=6, beats=piece.beats, **how)
    out = [(inst, strings[s], bends[s], 0) for s in strings if strings[s]]
    if dead and inst == "guitar-archtop":
        out.append(("guitar-archtop hand", dead, (), HAND_DB))
    return out
