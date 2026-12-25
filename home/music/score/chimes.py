"""The two chimes that end an update, played like round 6: chords rolled, everything rings out by itself."""
import sys, os, numpy as np, soundfile as sf
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(os.path.dirname(HERE))]
import score as S, song
from studio import hands, mix
# (beat, note, strength, thousandths of a second late). Finished: the idea climbs home to a high B. Failed: two soft steps down, E to B.
CHIMES = {
    "finished": dict(vibraphone=[(0, "D#5", 60, 0), (.5, "F#5", 66, 0), (1, "B5", 84, 6)], bass=[(1, "B2", 72, 0)],
                     guitar=[(1, "D#3", 48, -60), (1, "G#3", 50, -40), (1, "C#4", 54, -20), (1, "F#4", 60, 0)], harp=[(1.5, "F#5", 40, 0), (2, "D#6", 52, 8)]),
    "failed": dict(vibraphone=[(0, "C#5", 58, 0), (1, "B4", 64, 10)], bass=[(0, "E2", 60, 0), (1, "B2", 54, 0)],
                   guitar=[(0, "E3", 44, -36), (0, "G#3", 46, -18), (0, "B3", 50, 0), (1, "D#3", 44, -60), (1, "F#3", 46, -30), (1, "B3", 52, 0)])}
if __name__ == "__main__":
    for name, parts in CHIMES.items():
        p = song.Hands(); p.bars, p.seconds = 2, 8 * song.BEAT; p._at = np.arange(9) * song.BEAT
        for part, notes in parts.items():
            inst = {"bass": "bass-soft", "guitar": "guitar-archtop"}.get(part, part)
            out = []
            for b, n, v, ms in notes:
                stop = 1 if name == "failed" and b == 0 and part in ("guitar", "bass") else 7
                out.append((b * song.BEAT + ms / 1000, (stop - b) * song.BEAT, S.key(n), v, {"release": .5}))
            p.part(part, inst, hands.struck(sorted(out, key=lambda n: n[:4]), 70), [dict(at=b, key=S.key(n), long=1, late=ms / 1000) for b, n, v, ms in notes])
        y = mix.mix(p, song.TRACKS, None, None, False, song.dry(p), **{**song.MASTER, "loudness": -20})[0][int(mix.LEAD * mix.SR):][:int(5.2 * mix.SR)]
        n = int(2.6 * mix.SR); y[-n:] *= (np.cos(np.linspace(0, np.pi, n))[:, None] + 1) / 2
        sf.write(os.path.join(HERE, "out", f"chime-{name}.wav"), y, mix.SR, subtype="FLOAT"); print(name, len(y) / mix.SR, np.abs(y).max())
