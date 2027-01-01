# Live TV

Television from an aerial, with a remote: the channels, a guide, and a picture that can be paused. It
needs a TV tuner in a USB port. Nothing of this uses the internet, and there is no account.

"Live TV" is a working name.

![Watching a channel](../pictures/live.jpg)
![The guide](../pictures/live-guide.jpg)

## What it does

| Press | Watching | Guide |
|---|---|---|
| OK | The buttons: guide, channels, stop and go on, captions, sound, back to now | Watch what is on now, or read about what comes later |
| Up, down, or the channel keys | The next channel | Move. The channel keys go six further |
| Left, right | Ten seconds back or on, as far as it was kept | Earlier, later |
| Play | Stop, go on | |
| Numbers | That channel. A point or a minus sign for one like 7.2 | |
| Guide | The guide | Back to the picture |
| Menu, or hold OK | The buttons | |
| Back | Leave the app | Back to the picture |

- **Finding channels** happens once, and takes some minutes. The app takes the frequencies from the time
  zone of the device. When it finds nothing, it can look on all of them.
- **"Channels"** is the list of all. There one can look for them again, make one a favourite, which puts it
  first in the guide, or put it away. If all that a search finds were put away, they come back.
- **Encrypted channels** are counted, and left out. The app has nothing that could open them.
- **Pausing** works for half an hour. Then the app lets go of the tuner and the disk, and OK shows what is on now.
- **Its place:** while a tuner is plugged in, it stands third on the home screen, after Crumpet Market and Browser.
  Without one it is among the last. Once somebody has moved, added or removed a tile there, it keeps its place.
- **The home screen** pauses too, and coming back goes on at the same place, or live after half an hour.
  Turning the TV off is a pause as well. A search goes on meanwhile, and nothing plays until one is back.
- **The guide** only comes from the channel that is on, and those that share its frequency. So
  `crumpet-live-guide.timer` goes through all of them every four hours, if a tuner is there and nobody watches.
- **Captions and sound** in the language that was chosen stay chosen on the other channels.
- **Children:** the home screen does not let a child open the app before a parent allowed it, and says that
  nothing in it is held back by age.

`crumpet-live --find` looks for channels without a screen and lists them. `crumpet-live --guide` is
what the timer starts.

## What it can receive

| Where | Standard | Tried with |
|---|---|---|
| USA, Canada, Mexico, South Korea | ATSC 1.0 | Made-up recordings |
| Europe, Australia, much of Asia and Africa | DVB-T, DVB-T2 | Made-up recordings, and DVB-T with [vidtv](https://docs.kernel.org/driver-api/media/drivers/vidtv.html), a tuner that Linux pretends to have |

**No real tuner and no real broadcast has been tried yet.** A tuner works if Linux has a driver for it, and some
need firmware too. The wiki of LinuxTV has lists of them.

## What is kept

| What | Where | How long |
|---|---|---|
| The channels | `~/.local/share/crumpet-live/channels.json` | Until the next search |
| The guide | `~/.cache/crumpet-live/guide.json` | Until it is over |
| What was sent in the last minutes | In memory, 32 to 160 MB | While watching |
| The same, once somebody paused or went back | A file without a name in `~/.cache/crumpet-live`, at most 4.5 GB and a quarter of what is free. If the disk gets full, what is there stays | Until it is live again. It is gone too when the app ends in any way |
| The last channel, captions, sound | `~/.config/crumpet-live.conf` | |

## How it is made

| File in `src/` | What it does |
|---|---|
| `tuner` | Asks Linux for a frequency and takes what comes. The tests put a folder with recordings in its place |
| `plan` | Which frequencies a country uses |
| `mux`, `text`, `codes.h` | Read the tables of channels and programmes, and their texts |
| `filter`, `store` | Take one channel out of a frequency, and keep its last minutes |
| `receiver` | Does all of this in a thread of its own |
| `channels` | What is remembered |
| `picture` | The only file that knows mpv, which plays it |
| `live`, `remote.h` | What the screens in `ui/`, and the rest of the system, can ask for |

Choices, and why:

- **Our own reading of the tables.** Tvheadend is a server with a web page, and Kaffeine is made for a mouse
  and Qt 5. libdvbv5 would have done half of it. The tables are published, and our reading of them
  links nothing but Qt, so it stays free of the GPL.
- **mpv plays**, not Qt as in Photos. Much of what is broadcast is interlaced (1080i), and Qt
  Multimedia does not take the lines apart. mpv is in the image already, for casting. Arch builds it and
  FFmpeg under the GPL, so the finished app is under the GPL 3 too, although its own code is not.
- **What is broadcast is opened in the app itself**, without a wall around it. Somebody who sends their own
  signal to an aerial could try to use a fault in FFmpeg. mpv in a process of its own could not
  draw into our window as simply. So FFmpeg may only use the few kinds of picture and sound that
  television has, and the tables have limits for how much is kept of them.

The standards: [ATSC A/65](https://www.atsc.org/atsc-documents/a652013-program-and-system-information-protocol-for-terrestrial-broadcast-and-cable/)
for channels and guide in North America, [ETSI EN 300 468](https://www.etsi.org/deliver/etsi_en/300400_300499/300468/)
for DVB, and [Linux's interface to tuners](https://docs.kernel.org/userspace-api/media/dvb/dvbproperty.html).
The code tables for ATSC's packed texts were compared with those in MythTV, and are the same.

`words/` has the texts in the eleven languages besides English that the home screen speaks. A test
fails when one is missing. `tests/live.cpp` tries the tables, the store and the search, `tests/watch.cpp` the app with
mpv but without its screens. With `LIVE_OFTEN=20` it changes channels more often, for what only goes wrong now and then. `tests/air.py` makes the recordings, with invented channels. To see the app with them:

```sh
python3 home/live/tests/air.py FOLDER
CRUMPET_LIVE_AIR=FOLDER crumpet-live
```

## Not there yet

- It does not [read itself aloud](../../docs/READING-ALOUD.md), as Help and Weather do.
- A real tuner, a real aerial, a real TV and its remote.
- ATSC 3.0. Users of another app reported in January 2026 that copy-protected channels do not work
  there, and we will not try to get round that.
- Cable, satellite, and the standard of Japan and Brazil (ISDB-T).
- Tuners on the network, such as HDHomeRun.
- Recording, reminders, and a second tuner for a second channel.
- The packed guide texts of Freeview HD in the United Kingdom, teletext, and age ratings.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
