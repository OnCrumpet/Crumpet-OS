# The music of the home screen

"Happy but thoughtful" is in B major, 90 beats a minute, 40 bars and 1:47 long, and joins its own
beginning without a gap. It is quiet on purpose, about -35 LUFS. In the middle of its slider it is
played as it is.

`layers/` has it in parts of the same length, to the sample. Which of them are heard follows what
someone does. `src/mix.cpp` has the rules and the loudness, `ui/Main.qml` says which moment it is,
and `beats.json` has the beats, so that every change falls on one.

| Moment | What plays |
|---|---|
| At home | double bass, guitar, vibraphone with the tune, harp, and very soft brushes that keep time. Behind them the ambience: strings and a bowed vibraphone that hold notes of each chord |
| In the settings | double bass, guitar, brushes and the ambience, a little softer |
| In a child's profile | a thumb piano has the tune instead of the vibraphone |
| Nobody pressed a key for a minute, or a child's time is over | guitar, harp and the ambience |
| Someone types, or is asked for the PIN | only the ambience, which comes forward a little. Low cellos give it a ground, and the bowed vibraphone recalls the tune |
| Nobody pressed a key for five minutes | the same, until the screen goes dark after ten |
| Someone watches an update in Settings > System | soft bells on every half beat, from 65% on also an octave higher. The others step back. Then a chime says how it went |
| Moving, pressing, the quick menu | no change |
| Anything else makes a sound, also the voice that reads the screen | nothing, until it has been quiet for three seconds |

- **Who made it:** Claude wrote it for Crumpet as a score. Recorded instruments play it, and it was
  mixed with its own scripts. No melody was taken from another piece, and no music generator was used.
- **What is in it that others made:** single recorded notes, all CC0 1.0. Vibraphone, harp, marimba
  (the bells, and the low notes of the chimes) and thumb piano are from the [Versilian Community Sample
  Library](https://github.com/sgossner/VCSL), and so is the bowed vibraphone of the ambience. Its
  violas and cellos are from [VSCO 2 Community Edition](https://github.com/sgossner/VSCO-2-CE). The
  others are by Karoryfer: the double bass is
  [Sneakybass](https://github.com/sfzinstruments/karoryfer.sneakybass), the guitar
  [Shinyguitar](https://github.com/sfzinstruments/karoryfer.shinyguitar), and the brushes [Swirly
  Drums](https://github.com/sfzinstruments/karoryfer.swirly-drums).
- **Format:** Opus, 48 kHz, 64 kbit/s for each layer, 10.3 MB in all.

The two chimes and the sounds of the buttons ([`../clicks`](../clicks/README.md)) are meant for all of
Crumpet. The chimes are low and warm, with F#4 on top, and as loud as the higher ones that were here
before.

`score/` has every note (`score.py`), how each player ends a note and the mix (`song.py`), the ambience
(`ambience.py`), and how a hand plays (`hands.py`). They are here to be read and changed. To play them
they need our music studio, a folder of recordings and tools that is not public yet. `chimes.py` is no
program, only the notes of the chimes and how they are played.

## What to keep when it changes

This is the sixth version, and what the five before it did wrong is the reason for most of these.

- **Background.** Few players, in small rooms.
- **Ambience, clearly there but behind the players.** In the first version it was 4 dB louder than
  the tune, which was too strong, and 16 dB softer was too faint. Now it is 7 dB softer, holds notes
  of each chord and marks no beat. `ambience` in `src/mix.cpp` makes it stronger or fainter without
  a new recording.
- **Moments without players.** Then the ambience has to be music by itself, which is what the layer
  `ambience-alone` is for. Reading Help would be such a moment too, but Help is an app of its own,
  and the music ends with every app.
- **A clear beat.** Bass and guitar play on the first beat of every bar, the tempo never bends, and
  the chord changes once a bar, seldom twice.
- **Notes end by themselves.** They ring until the chord changes or the string is played again. An
  earlier version cut 56 of them off.
- **No bar comes back exactly as it was,** but it is always clearly the same player.
- **Hands, not dice.** Strings of one strum differ in strength and arrive unevenly, each finger has
  its habits, and a hand comes a little late after a rest. How much was measured in 60 recordings of
  six guitarists: [GuitarSet](https://zenodo.org/records/3371780) (Xi and others, 2018, CC BY 4.0).
  How much drummers change from bar to bar comes from 214 performances in the [Groove MIDI
  Dataset](https://magenta.withgoogle.com/datasets/groove) (Google, CC BY 4.0). Only numbers were
  taken from them, no notes and no sounds. Around the beat our players stray half as far as people.
- **Only CC0 recordings,** because each layer is close to being one bare instrument.
- **Written by hand,** without a model that generates music and without anybody else's melody.

A file of your own takes its place: put it at `~/.local/share/crumpet-home/music/home.ogg` and sign
in again. It plays as it is, whatever you do. It has to be Ogg Opus:
`ffmpeg -i song.flac -c:a libopus -b:a 96k home.ogg` makes one. Most songs are much louder than this
one, so turn them down there or in Settings > Sound.
