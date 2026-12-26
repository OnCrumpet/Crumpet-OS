# Radio and music

Radio stations over the internet, and one's own music from this device, a USB stick and the folders that
computers and network drives at home share. Large tiles, made for a remote. There is no account.

"Radio and music" is a working name. It is a simple app until there is a Crumpet Music, which can take over.

![The first page](../pictures/radio.jpg)
![Stations](../pictures/radio-stations.jpg)
![What plays](../pictures/radio-playing.jpg)

The stations, songs and covers in these pictures are made up.

## What it does

| Press | First page, stations, albums | What plays |
|---|---|---|
| Arrows | Move | Move between the buttons. On the line of a song: ten seconds back or on |
| OK | Open it, or play it | The button |
| Hold OK | On a station: keep it on the first page, or no longer | |
| Play, next, previous | What plays now | The same |
| Back | One page back. From the first page to the home screen, and the music goes on | One page back |

- **Radio** begins with the stations of the country that was chosen in the first setup. Those that many people there
  know come first, then the most played ones. One can choose among kinds of music and news, every
  other country, and a search in all of them.
- **Your music** shows albums with their covers, from the folders Music and Downloads, from sticks, and from every
  shared folder that was opened in [Crumpet Files](../files/README.md) once. "Places" switches one off.
- **It goes on playing** when one leaves the app. The home screen shows what plays, and can stop it. When
  nothing has played for ten minutes, an app that was left ends by itself.
- **A station that stops** is tried again three times. Then the app looks whether it has moved, and says when it cannot be heard.
- **After three minutes** the page of what plays goes dark, with its title moving about, to spare the screen.
- **Children:** a parent can give it to a child like any app. It knows no age limits, as
  [docs/FAMILY.md](../../docs/FAMILY.md) says.

## What is sent, and to whom

Nothing before somebody opens "Radio" or a station. Music of one's own never needs the internet.

| To whom | What | When |
|---|---|---|
| [Radio Browser](https://www.radio-browser.info), a list of stations that volunteers keep up | The country, the kind, or what was typed | When the stations are shown or looked for. What it said about a country is kept for twelve hours. For a month it is still shown at once, while the radio asks again |
| The same | The number of a station | When that station does not answer, to ask where it is now. When it is played, only if "Help Radio Browser" was switched on. It is off at first |
| The station | That somebody listens | While it plays |

All of them see the internet address of the device. The app says that it is `CrumpetOS-Radio`, as Radio Browser
[asks programs to](https://api.radio-browser.info/), and nothing about the person or the device.

## What is kept

| What | Where |
|---|---|
| The stations one keeps, and the last twelve things played | `~/.local/share/crumpet-radio/kept.json` |
| The country, the order, places that are off | `~/.local/share/crumpet-radio/radio.conf` |
| Lists of stations, what was found in folders, covers made small | `~/.cache/crumpet-radio` |

Of a stick only an album that was played is remembered: its name, whose it is, and where on the stick it lies. Nothing is written into the folders with the music.
"Forget what was played lately" is under "More" on the page with the stations.

## How it is made

| File | What it does |
|---|---|
| `src/stations.cpp` | Reads what Radio Browser says, cleans names, puts them in order |
| `src/finder.cpp` | Asks Radio Browser |
| `src/songs.cpp`, `src/look.cpp` | Make albums out of songs. `look` is a program of its own, which reads the songs with TagLib |
| `src/library.cpp`, `src/covers.cpp`, `src/share.cpp` | Places, search, covers, shared folders |
| `src/deck.cpp`, `src/cell.cpp` | What plays: mpv, behind a wall |
| `src/kept.cpp` | What is remembered |
| `src/radio.cpp`, `src/remote.h` | What the screens in `ui/`, and the rest of the system, can ask for |
| `known.json` | The names of well-known stations, by country |
| `words/` | The texts in the eleven languages besides English |

Choices, and why:

- **Written new.** [Shortwave](https://gitlab.gnome.org/World/Shortwave) and [Elisa](https://apps.kde.org/elisa/)
  are good, but made for a mouse or a finger, and each does only one of the two. This one looks and
  behaves like the other apps here, and can be read aloud.
- **Radio Browser** is the only large list that is
  [in the public domain](https://api.radio-browser.info/) and needs no key. Anybody can add to it, so
  the app takes nothing in it for granted: names are cleaned, and addresses at home are refused.
- **`known.json`**, as the list counts clicks and not listeners. The most clicked ones in a country are
  often not those that people there know. It has only names. A station that is not in the list is left out.
- **What plays is behind a wall.** Anybody can send anything as a station or a song. So mpv is a process of its own, which
  bubblewrap keeps from everything else: for a station it has the internet and no files, for a song the folders with
  music and no internet. It cannot record, as its sound goes through the
  [settings that casting uses](../../cast/session/sound.conf).
- **mpv is run as a program and not linked**, and TagLib only in `look`. The app itself links Qt and KDE Frameworks,
  both under the LGPL, so it can get another licence later.
- **No logos of stations.** They belong to the stations, and fetching them would tell each one's web server
  what is looked at. A coloured plate with the name takes their place.
- **The kinds of radio are on the first page**, and three of them where there is no music yet. In the try with the simulated
  audience, Walter came for old jazz, found "Your music" empty and never got to the jazz stations. No free recordings from
  archives are offered: which of them may be played where was not looked into.
- **Back puts the window away** while something plays, and does not close it. So the home screen knows that the app
  is open, and can close it.
- **"Help Radio Browser" is off.** Counting a click helps others to find stations, but it tells what one listens to.
- **Pausing a station ends it.** What was kept meanwhile would be old.

The home screen can open the stations of one kind: `Apps.startWith("io.github.oncrumpet.radio", "radio://news")`. In the place
of `news` can be `pop`, `oldies`, `rock`, `jazz`, `classical`, `country`, `dance`, `calm` and `christmas`. Anything else
opens the app as it is. Nothing plays until somebody chooses a station.

`share.cpp` is the same as in Crumpet Films (`home/films`), and is to be shared with it once both are in.

`tests/radio.cpp` tries names, lists, albums and the asking, with a server of its own. `tests/play.cpp` tries the
app without its screens, with mpv, a station and songs that it makes. To see the app with a made-up list:

```sh
crumpet-radio --server http://ADDRESS
```

## Not there yet

- Tried without a graphics card and with a remote's keys only: no real TV, stick or network drive.
- Addresses at home are refused when they are written as one. A name that stands for one, or a station that leads to
  one, is not noticed. An entry in the list could so make
  the player ask a device at home for something. What came back would be played, and go nowhere else.
- Everybody who uses this device's home screen shares the kept stations.
- No playlists, no podcasts, no texts of songs, no sleep timer, and no music from services with an account.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
