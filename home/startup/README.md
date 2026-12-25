# The sound when the device starts

"Slow breath": three calm notes on a vibraphone, over violas and cellos that swell and let go. It is
6.4 seconds long, in B major like the music of the home screen, and about as soft as its chimes:
-32 LUFS in its loudest moment. Andrew chose it from four on 25 December 2026.

It is heard once for each start of the device, when the home screen is there. `src/startup.h` plays
it, and `ui/Main.qml` says when the moment fits: as for the music, and not while the screen is read
aloud. After the first setup it comes with the home screen, not before. Whoever opens an app
meanwhile makes it fade within half a second; before its first note, it waits again instead. If the TV's sound is not there within ten seconds, it
is left out. The music waits for it. Settings > Sound turns it off.

A second and a half of silence comes first, since a TV that wakes up for a sound can swallow the
beginning. That number is a guess, and has not been tried on a real TV.

- **Who made it:** Claude wrote it for Crumpet as a score, and `score/startup.py` mixes it. No melody
  was taken from another piece on purpose, and no music generator was used.
- **What is in it that others made:** single recorded notes, all CC0 1.0. The vibraphone, struck and
  bowed, and the harp are from the [Versilian Community Sample
  Library](https://github.com/sgossner/VCSL), the violas and cellos from [VSCO 2 Community
  Edition](https://github.com/sgossner/VSCO-2-CE).
- **Format:** Opus, 48 kHz, 96 kbit/s, 90 KB. `score/startup.py` needs both collections, in folders
  named `vcsl` and `vsco2`, and Python with numpy, scipy, soundfile and pyloudnorm. Then:
  `ffmpeg -i startup.wav -c:a libopus -b:a 96k startup.ogg`
