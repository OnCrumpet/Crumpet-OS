# The sounds of moving and pressing

Soft vibraphone, one set meant for all of Crumpet, so that a button sounds the same wherever someone
presses it. Crumpet Market still plays its own beeps. The notes are those of the B major pentatonic
scale and E, which sit well in the music of the home screen.

| File | When | Notes |
|---|---|---|
| `move-1`, `move-2`, `move-3` | moving. They take turns | F#5, G#5, D#5 |
| `ok` | pressing | B4 with F#5 |
| `back` | going back | F#5, then D#5 |
| `edge` | there is nothing further that way | E4 twice |

Each starts at once and is over within 0.4 seconds. They are as loud as the plain tones they took the
place of. ffmpeg's `ebur128` gives, over the loudest 0.4 seconds, about -37.5 LUFS for moving and -27 to
-28 for the others.

- **Who made them:** Claude, for Crumpet Market, with a quiet synthesised bell under some notes.
- **What is in them that others made:** single vibraphone notes from the [Versilian Community Sample
  Library](https://github.com/sgossner/VCSL), CC0 1.0.
- **Format:** Opus, 48 kHz. The program reads files of at most two seconds. A missing one stays silent.
