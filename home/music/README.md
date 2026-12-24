# The music of the home screen

`home.ogg` is a stand-in: "C4-c-bright-drier", which Andrew chose for Crumpet Market. It is in
B major, 66 beats a minute, and 2:55 long. It joins its own beginning without a gap.

- **Who made it:** it was written for Crumpet, as Python code that places every note and makes
  most of the instruments. Nothing in it is taken from another piece, and no music generator was
  used.
- **What is in it that others made:** single notes of a vibraphone, from the
  [Versilian Community Sample Library](https://github.com/sgossner/VCSL) (CC0 1.0).
- **Format:** Opus, 48 kHz, 96 kbit/s, 2.3 MB, about -29 LUFS. That is quiet on purpose. In the
  middle of its slider it is played as it is.

The code that makes it is not in this repository yet.

A file of your own takes its place: put it at `~/.local/share/crumpet-home/music/home.ogg` and sign
in again. It has to be Ogg Opus: `ffmpeg -i song.flac -c:a libopus -b:a 96k home.ogg` makes one.
Most songs are much louder than this one, so turn them down there or in Settings > Sound.
