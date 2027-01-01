# Softer loud sounds

For the evening, when somebody sleeps next door: explosions and adverts get quieter, and what is said stays as it
is. It is a switch in the quick menu and in Settings > Sound, and it works in every app.

| File | What it is |
|---|---|
| `evener.c` | What is done to the sound, as a LADSPA plugin. It was written for this; the one file it needs, `ladspa.h`, is under the LGPL and only used while it is built |
| `night.conf` | A PipeWire program that runs the plugin |
| `crumpet-night-sound.service` | Starts it. `../src/night.cpp` switches it on and off |

PipeWire calls this a [smart filter](https://pipewire.pages.freedesktop.org/wireplumber/policies/smart_filters.html):
WirePlumber puts it between whatever plays and the output in use, and takes it out again when it ends. Nothing runs
while the switch is off, and the volume stays what it was.

What `evener.c` does, for both sides together so that nothing wanders:

1. Below 100 Hz there is up to 5 dB less. That is what goes through walls.
2. Around 2.5 kHz, where speech is told apart, there is 2 dB more.
3. Above about -28 dB each 3 dB more in the film become 1 dB more in the room. It hears 5 ms ahead, so the first
   moment of a bang is caught too, and lets go within about half a second.

A tone at -30 dB, about where speech in a film is, comes out as it went in. One at -8 dB comes out at about -21
(`../tests/night.cpp`).

Nothing is ever made louder but for those 2 dB. Who wants to understand more turns the volume up, and the loud parts
are held back.

## Not there yet

- It has two sides only. While it is on, surround sound is mixed down to two, also on a receiver that could play
  more.
- A program that names the output it plays on, instead of taking the one in use, goes past it. Sound that is handed
  to a receiver undecoded does too.
- It was listened to by nobody yet, only measured.
