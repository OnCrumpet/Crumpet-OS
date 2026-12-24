# The music of the home screen

"Happy but thoughtful" is in B major, 86 beats a minute, 40 bars and 1:52 long, and joins its own
beginning without a gap. It is a proposal: nobody has chosen it yet. It is quiet on purpose, about
-35 LUFS. In the middle of its slider it is played as it is.

`layers/` has it in parts of the same length, to the sample. Which of them are heard follows what
someone does. `src/mix.cpp` has the rules and the loudness, `ui/Main.qml` says which moment it is,
and `beats.json` has the beats, so that every change falls on one.

| Moment | What plays |
|---|---|
| At home | double bass, guitar, vibraphone with the tune, harp |
| In the settings | double bass and guitar, a little softer |
| In a child's profile | a thumb piano has the tune instead of the vibraphone |
| Nobody pressed a key for a minute, or a child's time is over | guitar and harp |
| Someone watches an update in Settings > System | soft bells on every half beat, from 65% on also an octave higher. The others step back. Then a chime says how it went |
| Moving, pressing, the quick menu | no change |

- **Who made it:** Claude wrote it for Crumpet as a score. Recorded instruments play it, and it was
  mixed in Ardour. No melody was taken from another piece, and no music generator was used.
- **What is in it that others made:** single recorded notes, all CC0 1.0. Vibraphone, harp, marimba
  (the bells) and thumb piano are from the [Versilian Community Sample
  Library](https://github.com/sgossner/VCSL), the double bass is from [VSCO 2 Community
  Edition](https://github.com/sgossner/VSCO-2-CE), and the guitar is the [FreePats Spanish classical
  guitar](https://github.com/freepats/spanish-classical-guitar).
- **Format:** Opus, 48 kHz, 64 kbit/s for each layer, 7.1 MB in all.

The score and the mix are not in this repository yet.

A file of your own takes its place: put it at `~/.local/share/crumpet-home/music/home.ogg` and sign
in again. It plays as it is, whatever you do. It has to be Ogg Opus:
`ffmpeg -i song.flac -c:a libopus -b:a 96k home.ogg` makes one. Most songs are much louder than this
one, so turn them down there or in Settings > Sound.
