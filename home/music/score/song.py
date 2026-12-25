"""The TV's home screen, round 6: every layer, the version that was chosen. Listen to it before changing a note.

  python songs/home-music/song.py                everything into out/
  python songs/home-music/song.py try 1 16       the home layers, bars 1 to 16 only

What each player does with the end of a note:
  vibraphone  has a pedal: notes of one chord ring into each other, a step to the next note damps the last one just after
              the next has spoken, and the pedal is changed just after each new chord
  guitar      a string rings until it is plucked again or the hand moves to the next chord
  harp        rings. When the chord changes, the strings that don't belong to it are damped, one after the other
  bass        one string: joined notes run into each other, the others are let go before the next
"""
import json
import os
import sys

import numpy as np
import soundfile as sf

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(os.path.dirname(HERE))]
import score as S                                                     # noqa: E402
from studio import check, hands, mix, play, takes                     # noqa: E402

HOME = ("bass", "guitar", "vibraphone", "harp", "brushes")
BEAT = 60 / S.TEMPO
END = S.BARS * 4


def changes(at):
    """The beat at which the chord changes next."""
    b = int(at // 4)
    here = S.chord(at)
    t = 4 * b + 2 if at % 4 < 2 else 4 * b + 4
    while S.chord(t) == here and t < at + 16:
        t += 2
    return t


def tones(at):
    root = S.CHORDS[int(at // 4) % S.BARS][0]
    return {k % 12 for k in S.strings(at)} | {S.STEP[root[0]] + root[1:].startswith("#")}


def played(notes, how):
    """Score notes to (start, seconds, key, strength, how), seconds from the first beat."""
    notes = sorted(notes, key=lambda n: (n["at"], n["key"]))
    out = []
    for n in notes:
        t0 = n["at"] * BEAT + n["late"]
        after = [m for m in notes if m["at"] > n["at"]]
        soft = .15                                                    # seconds in which the note dies once it is let go
        written = (n["at"] + n["long"]) * BEAT
        if how == "pedal":
            off, soft = min(changes(n["at"]) * BEAT + .10, written + 1.2), .8
            nxt = after[0] if after else None
            if nxt and abs(nxt["key"] - n["key"]) <= 2:                    # a step: two neighbours would blur
                off, soft = min(off, nxt["at"] * BEAT + nxt["late"] + .05), .6
            elif nxt and off < nxt["at"] * BEAT and nxt["at"] - n["at"] < 3:
                off = nxt["at"] * BEAT + .05
        elif how == "string":
            soft = .35
            again = [m["at"] for m in after if m["string"] == n["string"]]
            off = min([changes(n["at"]) * BEAT + .015 * n["string"]] + [a * BEAT for a in again[:1]])
        elif how == "ring":
            t, off, soft = changes(n["at"]), 0, .9
            while t < n["at"] + 8 and n["key"] % 12 in tones(t % END):
                t = changes(t)
            off = min(t * BEAT + .05 + .02 * (n["key"] % 5), t0 + 4.5)
            rub = [m for m in after if abs(m["key"] - n["key"]) == 1]           # neighbours don't ring into each other
            if rub:
                off = min(off, rub[0]["at"] * BEAT + .05)
        elif how == "joined":
            off, soft = written, .5
            if after and n["at"] + n["long"] >= after[0]["at"] - .15:
                off, soft = after[0]["at"] * BEAT + .02, .4
        else:
            off = written
        if n.get("slide"):
            out.append((t0 - .085, .125, n["key"] - 1, n["v"] * .6, {"release": .15}))
        out.append((t0, max(.06, off - t0), n["key"], float(np.clip(n["v"], 8, 122)), {"release": soft}))
    return out


def rolled():
    """Slow chords on the harp that open a section: the last string falls on the beat, each a little stronger than the one below."""
    out = []
    for b, names in S.ROLLED.items():
        keys = [S.key(n) for n in names.split()]
        for i, k in enumerate(keys):
            out.append(dict(at=(b - 1) * 4, key=k, v=38 + 4 * i, long=4, late=-.062 * (len(keys) - 1 - i) ** 1.08, slide=False))
    return out


def sounded(job):
    """One voice of a part: a string of the guitar, or a whole instrument."""
    inst, notes, seconds, bends = job
    notes = [(a + mix.LEAD, *n) for a, *n in notes]
    bends = [(max(0.0, a + mix.LEAD), x) for a, x in bends]
    if inst == "dead strokes":                                        # keys below the guitar's own: damped strings and the body
        return takes.play(os.path.join(play.READY, "guitar-archtop.sfz"), notes, seconds, (), (), True, False)
    return play.play(inst, notes, seconds, (), bends)


def gently(notes):
    """The thumb piano, pressed and not flicked. The harder one was too aggressive for a menu. Its tick is rounded over 25 thousandths of a second,
    and all notes are about equally soft. It only colours the vibraphone, which has the tune in a child's profile too."""
    return [(s, l, k, 40 + (v - 60) * .35, {**how, "attack": .025}) for s, l, k, v, how in notes]


def dry(p, only=None):
    """All parts at once, each string by itself. The form mix.mix() wants."""
    from concurrent.futures import ProcessPoolExecutor
    jobs = [(name, j) for name, q in p.parts.items() if not only or name in only for j in q["voices"]]
    with ProcessPoolExecutor(os.cpu_count()) as pool:
        out = {}
        for (name, _), x in zip(jobs, pool.map(sounded, [(i, n, mix.LEAD + p.seconds + mix.TAIL, b) for _, (i, n, b) in jobs])):
            out[name] = out[name] + x if name in out else x
    return out, 0.0, p.seconds


# Where a hand does something special: (bar, beat). What it does everywhere is in studio/hands.py.
SLIDES = {(9, 0): -1, (21, 0): -1, (30, 0): -1, (37, 0): -1}
LIFTS = {(3, 1.5), (5, 1.5), (9, 1.5), (10, 1), (13, 1.5), (14, 1), (15, 3), (18, 2.5), (25, 1.5), (26, 1), (29, 1.5), (31, 3), (39, 1.5)}
BASS_SLIDES = {4 * (b - 1) * BEAT: s for b, s in ((9, -2), (17, -1), (22, -2), (25, -1), (30, -1), (33, -2))}


def fingers():
    """The guitar: (strings, pitch curves, muffled touches)."""
    chords, lines = S.guitar(), S.picked()
    for n in lines:                                                   # a line is played on the string that is nearest
        n["string"] = int(np.argmin([abs(k - n["key"]) for k in S.strings(n["at"])]))
    return chords + lines, hands.guitar(chords + lines, lambda at: at * BEAT, changes, slides=SLIDES, lifts=LIFTS, eager=(20, 21), taps=(8, 16, 24, 32))


class Hands:
    """What the desk needs to know of a piece, with the notes already played."""
    tempo, bars, beats, seconds = S.TEMPO, S.BARS, 4, round(END * BEAT, 6)

    def __init__(self):
        self.parts = {}
        self._at = np.arange(END + 1) * BEAT

    def when(self, bar, beat):
        return (bar * 4 + beat) * BEAT

    def part(self, name, instrument, sound, grid, voices=None):
        self.parts[name] = dict(notes=[(int(n["at"] // 4), n["at"] % 4, n["key"], n["long"], f"/t{1000 * n['late']:.0f}" if n["late"] else "") for n in grid], instrument=instrument,
                                sound=sorted(sound, key=lambda n: n[:4]), voices=voices or [(instrument, sorted(sound, key=lambda n: n[:4]), ())], controls=(), knobs=None, feel={}, player=dict(roll=0))
        return self

    def play(self, name):
        return self.parts[name]["sound"]


def piece():
    p = Hands()
    bass = S.read(S.BASS)
    live, dead = [n for n in bass if not n["dead"]], [dict(n, key=35, v=n["v"] + 12) for n in bass if n["dead"]]
    low, rock = hands.bass(played(live, "joined"), BASS_SLIDES)
    p.part("bass", "bass-soft", low, live, [("bass-soft", low, rock)])
    p.part("bass-ghost", "bass-soft-ghost", hands.play("ghosts", played(dead, "")), dead)
    plucked, (strings, bends, thumps) = fingers()
    p.part("guitar", "guitar-archtop", sum(strings.values(), []), [dict(n, late=.005) for n in plucked], [("guitar-archtop", strings[s], bends[s]) for s in strings])
    p.part("guitar-hand", "guitar-archtop", thumps, [], [("dead strokes", thumps, ())])
    tune = S.read(S.TUNE)
    p.part("vibraphone", "vibraphone", hands.play("mallets", played(tune, "pedal")), tune)
    p.part("kalimba", "kalimba", gently(hands.play("thumbs", played(tune, "ring"))), tune)
    harp = S.read(S.HARP) + rolled()
    p.part("harp", "harp", hands.play("harp", played(harp, "ring")), harp)
    taps, sweeps = S.brushes()
    p.part("brushes", "drums-brushes", hands.play("brushes", played(taps, "")), taps)
    p.part("sweeps", "drums-brushes", hands.play("sweeps", played(sweeps, "")), sweeps)
    for name, which, inst in (("pulse-beats", "on", "marimba"), ("pulse-offbeats", "between", "marimba"), ("pulse-high", "high", "harp")):
        b = S.bells(which)
        p.part(name, inst, hands.play("bells", played(b, "ring")), b)
    return p


TRACKS = {
    "bass": dict(level=-24, eq=[("cut", 62), ("low", 75, -5), ("bell", 900, 2, 1)], squeeze=dict(over=2, ratio=2), sends={"room": -17}),
    "bass-ghost": dict(level=-40, eq=[("cut", 62)], sends={"room": -17}),
    "guitar": dict(level=-28.5, pan=-.28, eq=[("cut", 110), ("high", 3500, -2)], squeeze=dict(over=5, ratio=1.6), sends={"room": -10, "studio": -15}, width=.6),
    "guitar-hand": dict(level=-46, pan=-.28, eq=[("cut", 140)], sends={"room": -10, "studio": -15}, width=.6),
    "vibraphone": dict(level=-24.5, pan=.1, eq=[("cut", 160), ("high", 3000, 2)], squeeze=dict(over=6, ratio=1.6), sends={"studio": -10}, width=.6),
    "harp": dict(level=-29, pan=.35, eq=[("cut", 140)], sends={"studio": -8}, width=.6),
    "brushes": dict(level=-40, pan=-.08, eq=[("cut", 180), ("high", 7000, -3)], sends={"room": -11}, width=.7),
    "sweeps": dict(level=-41, pan=-.08, eq=[("cut", 300), ("high", 7000, -4)], sends={"room": -13}, width=.8),
    "kalimba": dict(level=-33, pan=.1, eq=[("cut", 160), ("high", 2200, -9)], squeeze=dict(over=2, ratio=3), sends={"studio": -8}, width=.6),
    "pulse-beats": dict(level=-29, pan=.2, eq=[("cut", 180), ("high", 5000, -2)], sends={"studio": -9}, width=.6),
    "pulse-offbeats": dict(level=-31, pan=-.2, eq=[("cut", 180), ("high", 5000, -2)], sends={"studio": -9}, width=.6),
    "pulse-high": dict(level=-33, pan=.3, eq=[("cut", 300)], sends={"studio": -8}, width=.6),
}
JOIN = {"bass-ghost": "bass", "guitar-hand": "guitar", "sweeps": "brushes"}                    # two sounds of one player
PLAYERS = HOME + tuple(JOIN)
MASTER = dict(loudness=-20, ceiling=-2, tone=[("cut", 35), ("bell", 1500, 1.5, .7)])


def joined(stems):
    for a, b in JOIN.items():
        if a in stems:
            stems[b] = stems[b] + stems.pop(a)
    return stems


if __name__ == "__main__":
    out = os.path.join(HERE, "out")
    os.makedirs(os.path.join(out, "stems"), exist_ok=True)
    p = piece()
    if True:
        kept = os.path.join(out, "dry.npz")
        if sys.argv[1:2] == ["again"]:                                # only the desk has changed: play nothing anew
            sound = dict(np.load(kept)), 0.0, p.seconds
        else:
            sound = dry(p)
        np.savez(kept, **{k: v.astype(np.float32) for k, v in sound[0].items()})
        home = ({k: v for k, v in sound[0].items() if k in PLAYERS}, *sound[1:])
        whole, stems, done = mix.mix(p, TRACKS, None, None, True, home, **MASTER)
        gain = 10 ** (done["gain_db"] / 20)
        for k in [k for k in sound[0] if k not in PLAYERS]:
            y = mix.mix(p, TRACKS, None, None, True, ({k: sound[0][k]}, *sound[1:]), loudness=0, ceiling=60, tone=MASTER["tone"])
            stems[k] = y[0] / 10 ** (y[2]["gain_db"] / 20) * gain
        stems = joined(stems)
        for k, v in stems.items():
            sf.write(os.path.join(out, "stems", k + ".wav"), v, mix.SR, subtype="FLOAT")
        sf.write(os.path.join(out, "mix.wav"), whole, mix.SR, subtype="PCM_24")
        json.dump(dict(seconds=p.seconds, beats_per_bar=4, beats=[round(p.when(b, k), 5) for b in range(S.BARS) for k in range(4)]), open(os.path.join(out, "beats.json"), "w"))
    text = check.report(whole, {k: v for k, v in stems.items() if k in HOME}, picture=os.path.join(out, "check.png"), title="home music, round 6", reference="calm")
    text = text if isinstance(text, str) else text[1]
    print(text, "\n" + str(check.on_time(done.pop("timing"))) + "\n" + done.pop("flow"), "\nmaster:", done)
