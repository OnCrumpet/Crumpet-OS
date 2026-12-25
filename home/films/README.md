# Crumpet Films

Your own films and series on the TV, with their covers, from this device, a USB stick, and the folders
that computers and network drives at home share. It is made for a remote and needs neither an account nor
the internet.

It fills in until the Movies/TV app that is planned for Crumpet exists. "Crumpet Films" is a working name.

![All films](../pictures/films.jpg)
![One series](../pictures/films-series.jpg)

The films and covers in these pictures are made up.

## What it does

| Press | All films | One film or series |
|---|---|---|
| Arrows | Move. Up from the first row: what was begun, then the buttons | Move |
| OK | Open it | Play |
| Hold OK | | On an episode: play, from the beginning, seen or not |
| Back | End a search, or leave the app | All films |

- **Go on watching** shows what was begun, and the next episode of a series. A film goes on five seconds
  before the place where it stopped.
- **After an episode** you are back at the series, with the next one ready. It never plays one by itself.
- **Places** switches each shared folder on or off, and a stick until it is taken out or the app is closed. A shared folder shows up here once it was
  opened in [Crumpet Files](../files/README.md), which is also where its password is kept.
- **A shared folder that is switched off** still shows its films, and says why they cannot be played.
- Sound and subtitles are chosen in the player: Down, or Menu.

It is not offered in [children's profiles](../../docs/FAMILY.md): it shows every film and knows no age limits.

## Where names and covers come from

Folders that were set up for Kodi or Jellyfin work as they are. The rules follow
[Jellyfin's for films](https://jellyfin.org/docs/general/server/media/movies/) and
[for series](https://jellyfin.org/docs/general/server/media/shows/), and
[Kodi's for covers](https://kodi.wiki/view/Movie_artwork).

| | In this order |
|---|---|
| Name and year | An [.nfo file](https://jellyfin.org/docs/general/server/metadata/nfo/) beside the film, the name of the file, such as `Metropolis (1927).mkv`, or that of its folder when only that one has the year |
| Cover | `Metropolis-poster.jpg` or `Metropolis.jpg` beside it. In a folder that has only this film also `poster`, `folder`, `cover`, `default` or `movie`. JPG, PNG and what else Crumpet Photos opens |
| No cover | A picture out of the film: after five minutes, or earlier when it is shorter or dark there |
| Episodes | `S01E02` or `1x02` in the name, or a number in a folder like `Season 1` or `Staffel 1` |

- Several files of one film in its own folder are versions of it, or parts (`cd1`, `cd2`) that play as one.
- Trailers, samples and folders such as `Extras` are left out, but only beside a film they belong to.
- Videos that a phone or camera named are left to [Crumpet Photos](../photos/README.md).

## What it keeps, and where

Nothing leaves the device, and nothing is written into the folders with the films.

| What | Where |
|---|---|
| What was seen, and how far | `~/.local/share/crumpet-films/seen.conf`. Films are in it as a number made of their name and size, not by name |
| Covers and pictures, made small, 400 MB at most, in a folder for each place | `~/.cache/crumpet-films/covers` |
| What was found in a shared folder, to show it at once the next time | `~/.cache/crumpet-films/*.found` |

Of a USB stick no picture and no list is kept. When a shared folder is taken off in Files, its list and its
pictures go too, at the latest when this app is opened the next time.

## How it is made

| File | What it does |
|---|---|
| `src/shelf.cpp` | Makes films and series out of names and notes. It knows no disk and no screen, and `tests/shelf.cpp` tests it |
| `src/scan.cpp` | Looks through folders |
| `src/library.cpp` | Places, order, search, and what plays next. `tests/library.cpp` tests it with folders and a film that it makes |
| `src/covers.cpp` | Covers and pictures out of films, in the background |
| `src/share.cpp` | Shared folders, through KDE's `kio-fuse` |
| `ui/`, `words/` | What is on the screen, and its texts in the eleven languages besides English |

It is written new, as [docs/APPS.md](../../docs/APPS.md) says. We looked at
[Kodi](https://github.com/xbmc/xbmc) (GPL-2.0-or-later), which does far more, but with a look, settings and
keys of its own. This app links Qt and KDE Frameworks, both under the LGPL. The player is that of Crumpet Photos,
and `ffmpeg` takes the pictures out of films, each a program of its own: a broken film stops only that one.

## Not there yet

- Tried without a graphics card, with a remote's keys and a Samba server in the same machine: no real TV,
  network drive or USB stick.
- Nothing is looked up on the internet, so a film without a cover beside it has none.
- Subtitle files beside a film (`.srt`) are not shown, only those inside it.
- Copies of whole discs (`VIDEO_TS`, `BDMV`) and disc images are left out.
- Everybody who uses this device's home screen shares one "Go on watching".
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
