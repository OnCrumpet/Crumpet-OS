"""The sound when the device starts, "Slow breath": a score that recorded instruments play.

  python startup.py SAMPLES OUT.wav    SAMPLES holds the CC0 collections of ../README.md, in the folders named in SETS

A score is a list of notes: (beat, pitch, strength in dB, thousandths of a second late). A beat is that of the
home screen's music, 90 a minute. It keeps to what all of Crumpet's music shares: B major, the vibraphone in
front, three rising notes that land at home, ambience behind the players, and notes that ring out by themselves.
"""
import glob
import os
import re
import sys

import numpy as np
import pyloudnorm
import soundfile as sf
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt, sosfiltfilt

SR = 48000
BEAT = 60 / 90
LEAD = .05                                                            # as in the music: beat one is this far into the file
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# folder and names, half steps from the name of a file to what it sounds, the seconds a note takes to come and to go
SETS = {
    "vibraphone": ("vcsl/Idiophones/Struck Idiophones/Vibraphone/Soft Mallets/Vibes_soft_*_v2_rr1_Main.wav", r"soft_([A-G]#?\d)", 12, 0, .9),
    "bowed": ("vcsl/Idiophones/Struck Idiophones/Vibraphone/Bowed/*.wav", r"bowed_([A-G]#?\d)", 12, .5, 1.4),
    "harp": ("vcsl/Chordophones/Composite Chordophones/Concert Harp/*_mf*.wav", r"KSHarp_([A-G]#?\d)", 0, 0, .9),
    "violas": ("vsco2/Strings/Viola Section/susvib/*_v1_1.wav", r"susvib_([A-G]#?\d)", 12, .7, 1.5),
    "cellos": ("vsco2/Strings/Cello Section/susvib/*_v1_1.wav", r"susvib_([A-G]#?\d)", 12, .7, 1.5),
}

# The harp was recorded 12 cents flat, which would beat against the vibraphone, in half steps.
TUNED = {"harp": .12}

# dB against the vibraphone, place from left (-1) to right (1), low cut and high cut in Hz, how much of the room. The
# places are those of the band in the home screen's music.
DESK = {
    "vibraphone": (0, .1, 150, 5200, .22), "bowed": (-6, 0, 250, 3800, .6), "harp": (-7, .35, 140, 6000, .30),
    "violas": (-9, .2, 170, 2400, .55), "cellos": (-9, -.2, 100, 2000, .5),
}

# Three chords, E, F sharp and B, with a voice of the strings moving by step under each note of the vibraphone.
SECONDS = 6.4
SCORE = {
    "vibraphone": [(0, "G#4", -5, 0), (1, "A#4", -4, 7), (2, "B4", 0, 14), (2, "F#4", -9, 20)],
    "cellos": [(-.4, "E3", -3, 0), (.9, "F#3", -3, 0), (1.85, "B2", 0, 0)],
    "violas": [(-.4, "B3", -3, 0), (.9, "C#4", -3, 0), (1.85, "D#4", 0, 0)],
    "bowed": [(1.9, "F#5", -2, 0)],
    "harp": [(2, "B2", -7, -120), (2, "F#3", -7, -58), (2, "C#4", -6, 0)]}
# The beat at which a note that does not belong to the next chord has to leave.
DAMPED = {("cellos", "E3"): 1, ("violas", "B3"): 1, ("cellos", "F#3"): 2, ("violas", "C#4"): 2}
MOMENT = -32.0                                                        # LUFS of the loudest 0.4 seconds


def key(name):
    n = name[0].upper()
    return 12 * (int(name[-1]) + 1) + STEP[n] + name.count("#") - name[1:].count("b")


def filtered(x, low, high):
    """Slopes of 12 dB, as gentle as a player who sits further away."""
    x = sosfilt(butter(2, low, "high", fs=SR, output="sos"), x, axis=0)
    return sosfilt(butter(1, high, "low", fs=SR, output="sos"), x, axis=0)


def level(x):
    """dB of the loudest 0.3 seconds: what the ear calls the strength of a note."""
    p, k = np.concatenate([[0], np.cumsum((x ** 2).mean(1))]), int(.3 * SR)
    return 10 * np.log10(max((p[k:] - p[:-k]).max() / k, 1e-15))


class Players:
    def __init__(self, folder):
        self.folder, self.kept = folder, {}

    def sample(self, inst, k):
        pattern, name, shift, _, _ = SETS[inst]
        files = {}
        for f in glob.glob(os.path.join(glob.escape(self.folder), pattern)):
            files[key(re.search(name, os.path.basename(f)).group(1)) + shift] = f
        near = min(files, key=lambda q: (abs(q - k), q))
        if (files[near], k) not in self.kept:
            x, rate = sf.read(files[near], always_2d=True)
            x = x[: int(9 * rate)] if x.shape[1] == 2 else np.repeat(x[: int(9 * rate)], 2, 1)
            x = resample_poly(x, 160, 147, axis=0) if rate == 44100 else x
            # Another pitch: the same recording a little faster or slower, at most a few half steps.
            speed = 2 ** ((k - near + TUNED.get(inst, 0)) / 12)
            at = np.arange(int(len(x) / speed) - 2) * speed
            x = np.stack([np.interp(at, np.arange(len(x)), c) for c in x.T], 1)
            loud = np.abs(x).max(1)
            start = max(0, int(np.argmax(loud > .04 * loud.max())) - int(.004 * SR))
            # Below the lowest note there is only the rumble of the room, which would pass for strength.
            x = sosfiltfilt(butter(2, 50, "high", fs=SR, output="sos"), x[start:], axis=0)
            self.kept[files[near], k] = x * 10 ** (-level(x) / 20)
        return self.kept[files[near], k]

    def note(self, inst, k, rings):
        """One note that rings for so many seconds and is then let go."""
        _, _, _, comes, goes = SETS[inst]
        x = self.sample(inst, k).copy()
        stop, soft, first = int(rings * SR), int(goes * SR), int(max(comes, .003) * SR)
        x = x[: stop + soft]
        x[:first] *= .5 - .5 * np.cos(np.linspace(0, np.pi, first))[:, None]
        n = min(soft, len(x))
        x[-n:] *= .5 + .5 * np.cos(np.linspace(0, np.pi, n))[:, None]
        return x


def room(seconds, seed, dark):
    """A small room, made of noise that dies away: early on a few walls, then a smooth tail that loses its highs first."""
    rng = np.random.default_rng(seed)
    t = np.arange(int(seconds * 1.3 * SR)) / SR
    y = rng.normal(size=(len(t), 2)) * np.exp(-6.9 * t / seconds)[:, None] * np.minimum(1, t / .02)[:, None]
    bright = sosfilt(butter(1, dark, "low", fs=SR, output="sos"), y, axis=0)
    y = sosfilt(butter(1, dark / 3, "low", fs=SR, output="sos"), y, axis=0) + bright * np.exp(-9 * t / seconds)[:, None]
    for i, ms in enumerate((11, 17, 23, 31, 41)):
        y[int(ms * SR / 1000), i % 2] += 6 * .75 ** i * np.abs(y).max() / 3
    y = np.concatenate([np.zeros((int(.012 * SR), 2)), y])
    return y / np.sqrt((y ** 2).sum(0).mean())


def moments(x):
    """LUFS of every 0.4 seconds, a hundred a second."""
    y = np.concatenate([np.zeros((int(.4 * SR), 2)), x, np.zeros((int(.4 * SR), 2))])
    for f in pyloudnorm.Meter(SR)._filters.values():
        y = sosfilt(np.concatenate([f.b, f.a])[None] / f.a[0], y, axis=0)
    p, k = np.concatenate([[0], np.cumsum((y ** 2).sum(1))]), int(.4 * SR)
    i = np.arange(0, len(y) - k, SR // 100)
    return -.691 + 10 * np.log10(np.maximum(p[i + k] - p[i], 0) / k + 1e-12)


def play(players):
    """(the whole, {player: what is heard of them}), both from the first sample of the file."""
    first = min(b * BEAT + late / 1000 for notes in SCORE.values() for b, _, _, late in notes)
    lead = max(LEAD, .02 - first)                                     # strings that swell start before beat one
    total = int(SECONDS * SR)
    near, far = room(1.1, 5, 5000), room(2.2, 6, 3600)
    stems = {}
    for inst, notes in SCORE.items():
        db, side, low, high, wet = DESK[inst]
        dry = np.zeros((total + 3 * SR, 2))
        for beat, pitch, v_db, late in notes:
            at = lead + beat * BEAT + late / 1000
            stop = DAMPED.get((inst, pitch))
            rings = (stop - beat) * BEAT + .05 if stop is not None else SECONDS
            x = players.note(inst, key(pitch), rings) * 10 ** ((v_db + db) / 20)
            # A softer stroke is a darker one too.
            if inst in ("vibraphone", "harp"):
                x = sosfilt(butter(1, 7000 * 10 ** (v_db / 20), "low", fs=SR, output="sos"), x, axis=0)
            a = int(at * SR)
            n = min(len(x), len(dry) - a)
            dry[a:a + n] += x[:n]
        dry = filtered(dry, low, high)
        middle = dry.mean(1, keepdims=True)
        dry = middle + .6 * (dry - middle)
        angle = (side + 1) * np.pi / 4
        dry = dry * np.array([np.cos(angle), np.sin(angle)]) * 2 ** .5
        tail = far if inst in ("violas", "cellos", "bowed") else near
        stems[inst] = dry + wet * np.stack([fftconvolve(dry[:, c], tail[:, c])[: len(dry)] for c in (0, 1)], 1)
    out = np.arange(total)[:, None] / SR
    gone = .5 + .5 * np.cos(np.pi * np.clip((out - .42 * SECONDS) / (.58 * SECONDS), 0, 1))
    stems = {k: x[:total] * gone for k, x in stems.items()}
    whole = sosfiltfilt(butter(1, 35, "high", fs=SR, output="sos"), sum(stems.values()), axis=0) * gone
    gain = 10 ** ((MOMENT - moments(whole).max()) / 20)
    return whole * gain, {k: x * gain for k, x in stems.items()}


if __name__ == "__main__":
    samples, out = sys.argv[1:3]
    whole, stems = play(Players(samples))
    sf.write(out, whole, SR, subtype="FLOAT")
    shares = ", ".join(f"{k} {level(x) - level(stems['vibraphone']):+.0f}" for k, x in stems.items() if k != "vibraphone")
    print(f"{len(whole) / SR:.1f} s, loudest moment {moments(whole).max():.1f} LUFS, peak {20 * np.log10(np.abs(whole).max()):.1f} dB. "
          f"Against the vibraphone, in dB: {shares}")
