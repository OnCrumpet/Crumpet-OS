# Listen

Radio stations and podcasts over the internet, and one's own music from this device, a USB stick and the folders that
computers and network drives at home share. Large tiles, made for a remote. There is no account.

Until 2027 it was called "Radio and music". Its folder, its command `crumpet-radio` and its id
`io.github.oncrumpet.radio` keep the old name, so that nobody loses a kept station or the place of the tile.

![The first page](../pictures/radio.jpg)
![Podcasts](../pictures/radio-podcasts.jpg)
![One podcast](../pictures/radio-show.jpg)
![Stations](../pictures/radio-stations.jpg)
![What plays](../pictures/radio-playing.jpg)
![A playlist](../pictures/radio-playlist.jpg)

The stations, podcasts, songs and covers in these pictures are made up.

## What it does

| Press | First page, stations, podcasts, albums | What plays |
|---|---|---|
| Arrows | Move | Move between the buttons. On the line of a song or an episode: ten seconds back or on |
| OK | Open it, or play it | The button |
| Hold OK | On a station or a podcast: keep it on the first page, or no longer. On an episode: it was heard, or was not. On an album or a song: add it to a playlist. On a song in a playlist: move it, or take it off | |
| Play, next, previous | What plays now. In an episode 30 seconds on, or 15 back | The same |
| Back | One page back. From the first page to the home screen, and the music goes on | One page back |

- **Radio** begins with the stations of the country that was chosen in the first setup. Those that many people there
  know come first, then the most played ones. One can choose among kinds of music and news, every
  other country, and a search in all of them.
- **Podcasts** begins with the best known ones in the language of the device. One can choose among kinds and languages, and
  search in all of them. A podcast shows its episodes, the newest first, or the oldest first where its makers say that
  it tells one story. An episode goes on where one stopped, also days later, and can play faster or slower.
- **Your music** shows albums with their covers, from the folders Music and Downloads, from sticks, and from every
  shared folder that was opened in [Crumpet Files](../files/README.md) once. "Places" switches one off.
- **Playlists** are in "Your music". A song that is on a stick that is not plugged in stays in its list and is left out
  while the others play. A child can add songs and take them off, but not rename or delete a list.
- **It goes on playing** when one leaves the app. The home screen shows what plays, and can stop it. When
  nothing has played for ten minutes, an app that was left ends by itself.
- **A station that stops** is tried again three times. Then the app looks whether it has moved, and says when it cannot be heard.
- **After three minutes** the page of what plays goes dark, with its title moving about, to spare the screen.
- **Children:** a parent can give it to a child like any app. While a child has the device, podcasts and episodes whose
  makers say that they are for grown-ups are not there. Radio and music know no age limits, as
  [docs/FAMILY.md](../../docs/FAMILY.md) says.

## What is sent, and to whom

Nothing before somebody opens "Radio", "Podcasts", a station or an episode. The covers of podcasts that were kept or
played are fetched again when they are no longer kept here, which the first page does. Music of one's own never needs the internet.

| To whom | What | When |
|---|---|---|
| [Radio Browser](https://www.radio-browser.info), a list of stations that volunteers keep up | The country, the kind, or what was typed | When the stations are shown or looked for. What it said about a country is kept for twelve hours. For a month it is still shown at once, while the radio asks again |
| The same | The number of a station | When that station does not answer, to ask where it is now. When it is played, only if "Help Radio Browser" was switched on. It is off at first |
| The station | That somebody listens | While it plays |
| GitHub, where [the list of podcasts](https://github.com/OnCrumpet/Crumpet-Lists) is | That somebody wants the list. Not what is looked for, as it comes as a whole, 8 MB | When podcasts are opened and the list here is older than a week |
| Whoever makes a podcast | That somebody wants its cover, its list of episodes or an episode | When it is on the screen, is opened or plays |

All of them see the internet address of the device. The app says that it is `CrumpetOS-Listen`, as Radio Browser
[asks programs to](https://api.radio-browser.info/), and nothing about the person or the device.

## What is kept

| What | Where |
|---|---|
| The stations and podcasts one keeps, and the last twelve things played | `kept.json` and, for podcasts, `podcasts.json` in `~/.local/share/crumpet-radio` |
| How far one came in an episode, for the last 2000 | `~/.local/share/crumpet-radio/marks.json` |
| Playlists | One file each in `Playlists` in the folder Music, so that they can be copied, and other players read them. Deleted ones go into the bin |
| The country, the order, places that are off, the speed for podcasts | `~/.local/share/crumpet-radio/radio.conf` |
| Lists of stations, the list of podcasts, what was found in folders, covers made small | `~/.cache/crumpet-radio` |

Of a stick only an album that was played is remembered: its name, whose it is, and where on the stick it lies. Besides playlists, nothing is written into the folders with the music.
"Forget what was played lately" is under "More" on the pages with the stations and the podcasts. It also forgets how far one came.

## How it is made

| File | What it does |
|---|---|
| `src/stations.cpp` | Reads what Radio Browser says, cleans names, puts them in order |
| `src/finder.cpp` | Asks Radio Browser |
| `src/shows.cpp` | Reads the list of podcasts, and the feed (RSS) of one |
| `src/podcasts.cpp`, `src/ask.h` | Fetch them, for the screens |
| `src/marks.cpp` | How far one came in an episode |
| `src/songs.cpp`, `src/look.cpp` | Make albums out of songs. `look` is a program of its own, which reads the songs with TagLib |
| `src/playlists.cpp` | Reads and writes playlists (`.m3u8`) |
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
- **The list of podcasts is Crumpet's own**, made each week from [Podcast Index](https://podcastindex.org) and Wikidata
  for all Crumpet apps, with some 48,000 podcasts. It needs no key and no account, and a search stays on the device.
  Asking Podcast Index itself needs a secret key, which an open source app cannot keep. Apple's search may
  [only be used to promote its store](https://performance-partners.apple.com/search-api).
- **Nothing in a podcast is believed either.** Feeds and covers come only over https and never from an address at home, are
  cut off when they are too large, and a feed with a document type is refused, as a few lines of that can fill the memory.
- **Covers of podcasts are shown**, unlike logos of stations. They tell podcasts apart, and the feed offers them for that.
  It tells the makers' web servers that somebody looks at the list, which "More" on that page says.
- **No episode starts by itself after another.** Who falls asleep does not wake up ten episodes later.
- **`known.json`**, as the list counts clicks and not listeners. The most clicked ones in a country are
  often not those that people there know. It has only names. A station that is not in the list is left out.
- **What plays is behind a wall.** Anybody can send anything as a station or a song. So mpv is a process of its own, which
  bubblewrap keeps from everything else: for a station it has the internet and no files, for a song the folders with
  music and no internet. It cannot record, as its sound goes through the
  [settings that casting uses](../../cast/session/sound.conf).
- **mpv is run as a program and not linked**, and TagLib only in `look`. The app itself links Qt and KDE Frameworks,
  both under the LGPL, so it does not fall under the GPL.
- **Playlists are M3U8 files** and no list of the app's own. A song within Music is written by the way to it from the list, so the
  whole folder can move. Lines that the app does not know stay as they are. An address on the internet in a list is not opened.
  A list with more than 10,000 songs or 4 MB is not shown, so that it is never cut short, and neither is one whose name ends in `.m3u` or `.M3U8`.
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
of `news` can be `pop`, `oldies`, `rock`, `jazz`, `classical`, `country`, `dance`, `calm` and `christmas`. `radio://podcasts` opens the
podcasts. Anything else opens the app as it is. Nothing plays until somebody chooses a station.

`share.cpp` is the same as in Crumpet Films (`home/films`), and is to be shared with it once both are in.

`tests/radio.cpp` tries names, lists, albums and the asking, with a server of its own. `tests/shows.cpp` tries the list
of podcasts, feeds, and what is kept of them. `tests/play.cpp` tries the
app without its screens, with mpv, a station, a podcast and songs that it makes. To see the app with made-up lists, where every address of a podcast is
asked as `http://ADDRESS/at/` and the address itself:

```sh
crumpet-radio --server http://ADDRESS
```

## Not there yet

- Tried without a graphics card and with a remote's keys only: no real TV, stick or network drive.
- Addresses at home are refused when they are written as one. A name that stands for one, or a station that leads to
  one, is not noticed. An entry in the list could so make
  the player ask a device at home for something. What came back would be played, and go nowhere else.
- Everybody who uses this device's home screen shares the kept stations.
- Nobody is told about a new episode. It is there when the podcast is opened. Episodes cannot be kept for a time without
  internet, and a podcast that is not in the list cannot be added by its address.
- On 1 January 2027, 148 real podcasts in twelve languages were fetched with this code: 146 gave their episodes, and of 25 that
  were played 24 did, from the fifth minute on. That was without the screens and the sound of a TV.
- Episodes that are films are left out.
- "Find something" on the home screen does not know podcasts yet.
- Playlists are no part of "Find something", and a song cannot be added from the first page. Songs in shared folders are known by
  their address there, which other players may not understand.
- No texts of songs, no sleep timer, and no music from services with an account.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
