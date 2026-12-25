"""The guitar by itself: what plays when the TV has been left alone for a minute. The band's guitar, heard almost alone,
was liked so much that it has a part of its own now. The feeling: unwinding.

  python songs/home-music/solo.py                after song.py; adds out/stems/solo.wav

One guitarist, three things at once, over the same 40 bars and chords as everybody else:
  the strokes   the same hand as in score.guitar(), a little lighter and picked more often than strummed
  the thumb     low roots, since the double bass is gone: one to a bar, now and then a second one
  the song      a slow line on the first string. It begins with the three rising notes, leaves the ends of its phrases open, and makes room in
                bars 33 to 36, where the harp has the tune.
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

HAND = ("A b a c | a b a F | P p P c | a b S H | P P P F | P P s p | a b a F | P p S H | R r R r | a b R e").replace("|", " ").split()
LINE = {
    1: "1 F#4 48 .5, 1.5 A#4 52 .5, 2 D#5 64 2", 2: "2.5 C#5 50 .5, 3 B4 54 1", 3: "1 G#4 46 .5, 1.5 B4 50 .5, 2 D#5 60 2", 4: "2 C#5 56 1, 3 B4 48 1",
    5: "1 F#4 48 .5, 1.5 A#4 52 .5, 2 C#5 62 2", 6: "2.5 D#5 54 .5, 3 B4 52 1", 7: "1 G#4 50 .5, 1.5 B4 56 .5, 2 E5 68 1.5, 3.5 D#5 54 .5", 8: "0 C#5 58 3",
    9: "1 F#4 50 .5, 1.5 C#5 56 .5, 2 F#5 68 2", 10: "2 D#5 58 1, 3 C#5 52 1", 11: ".5 G#4 46 .5, 1 B4 50 1, 2 D#5 60 2", 12: "1.5 C#5 52 .5, 2 B4 54 1, 3 G4 46 1",
    13: "1 A#4 52 .5, 1.5 C#5 58 .5, 2 F#5 70 2", 14: "2 D#5 60 1, 3 B4 54 1", 15: "0 E5 66 1.5, 1.5 D#5 56 .5, 2 C#5 60 1, 3 A#4 52 1", 16: "0 B4 58 4",
    17: "0 B4 56 1, 1 D#5 58 1, 2 F#5 68 2", 18: "0 C#5 58 1, 1 A#4 52 1, 2 F#4 50 2", 19: "0 G#4 50 1, 1 B4 54 1, 2 D#5 62 2", 20: "0 A#4 56 2, 3 A#4 48 1",
    21: "0 B4 58 1, 1 D#5 62 1, 2 G#5 72 2", 22: "0 G#5 60 1.5, 1.5 F5 60 .5, 2 D#5 62 2", 23: "0 E5 62 1.5, 1.5 D#5 54 .5, 2 B4 54 2", 24: "0 C#5 54 3",
    25: "2 D#5 54 2", 26: "2 B4 50 1, 3 F#4 46 1", 27: "1 G#4 46 .5, 1.5 B4 50 .5, 2 D#5 58 2", 28: "2 B4 50 2", 29: "1 F#4 48 .5, 1.5 A#4 52 .5, 2 C#5 60 2",
    30: "2 D#5 58 1, 3 F#5 62 1", 31: "0 E5 64 1.5, 1.5 D#5 54 .5, 2 C#5 56 1, 3 A#4 50 1", 32: "0 B4 54 4",
    37: "0 G#4 50 1.5, 1.5 B4 50 .5, 2 D#5 58 2", 38: "0 C#5 54 2, 2 B4 50 2", 39: "0 G#4 48 1, 1 B4 52 1, 2 E5 60 2", 40: "0 C#5 52 4"}
ROOT = {"Bmaj9": "B2", "G#m7": "G#2", "Emaj9": "E2", "Em69": "E2", "D#m7": "D#3", "C#m9": "C#3", "F#13": "F#2", "B69": "B2", "B/D#": "D#3", "C#9": "C#3", "F#9sus": "F#2"}
AGAIN = {5: 2, 10: 2.5, 13: 2, 18: 2, 21: 2, 22: 2, 26: 2, 30: 2.5, 37: 2}      # bars in which the thumb comes a second time
SLIDES = {(9, 0): -1, (21, 0): -1, (37, 0): -1}
LEVEL = -26.5                                                         # with rounder plucks than the band's guitar: nobody covers them here
HOME_GAIN = -.1                                                       # what the master of song.py does to the whole piece, in dB


def part():
    kept, S.HAND = S.HAND, HAND
    strokes = [dict(n, v=n["v"] - 7) for n in S.guitar()]
    S.HAND = kept
    line = [dict(n, string=0) for n in S.read(LINE)]
    thumb = []
    for b in range(1, 41):
        places = [0, 2] if len(S.CHORDS[b - 1]) > 1 else [0] + [q for a, q in AGAIN.items() if a == b]
        thumb += [dict(at=(b - 1) * 4 + q, key=S.key(ROOT[S.chord((b - 1) * 4 + q)]), v=(56 if q == 0 else 47) - 4 * (b % 2 == 0), long=4, string=0) for q in places]
    when, voices = (lambda at: at * song.BEAT), []
    for notes, seed, count, more in ((strokes, 71, 4, dict(slides=SLIDES, lifts={(3, 1.5), (13, 1.5), (25, 1.5), (39, 1.5)}, taps=(16, 32))), (line, 72, 1, {}), (thumb, 73, 1, {})):
        strings, bends, _ = hands.guitar(notes, when, song.changes, seed=seed, count=count, **more)
        voices += [("guitar-archtop", strings[s], bends[s]) for s in strings]
    return voices, strokes + line + thumb


def main():
    voices, notes = part()
    for n in notes:                                                   # every note belongs to its chord, or is on its way within it
        if n["key"] % 12 not in song.tones(n["at"]):
            print("outside the chord:", int(n["at"] // 4) + 1, n["at"] % 4, n["key"], S.chord(n["at"]))
    p = song.piece()
    p.parts = {"guitar": p.parts["guitar"]}
    p.part("guitar", "guitar-archtop", sum((v[1] for v in voices), []), [dict(n, late=.005) for n in notes], voices)
    sound = song.dry(p)
    t, was = dict(song.TRACKS["guitar"], level=LEVEL, pan=-.12, eq=[("cut", 70), ("high", 3000, -4)], squeeze=dict(over=3, ratio=2.5)), song.TRACKS["guitar"]
    song.TRACKS["guitar"] = t
    y = mix.mix(p, song.TRACKS, None, None, True, sound, loudness=0, ceiling=60, tone=song.MASTER["tone"])
    song.TRACKS["guitar"] = was
    return y[0] / 10 ** (y[2]["gain_db"] / 20) * 10 ** (HOME_GAIN / 20)


if __name__ == "__main__":
    y = main()
    sf.write(os.path.join(HERE, "out", "stems", "solo.wav"), y, mix.SR, subtype="FLOAT")
    print("solo", y.shape, "peak %.1f dB" % (20 * np.log10(abs(y).max())))
