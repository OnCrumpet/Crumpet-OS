# Move in

Brings someone's photos, files and contacts from the computer or phone they had before. Open "Move in"
on the new device, then open the address it shows in the browser of the old one. There is nothing to
install there, no account, no cable and no server in between: the two talk over the home network.

![What a TV shows](pictures/tv.jpg)
![What the old device shows](pictures/page.jpg)

## What can come along

| From | How |
|---|---|
| Windows, Mac, Linux, Chromebook | Whole folders, chosen or dragged onto the page. Choosing the whole home folder works too: Pictures, Music and so on each go to theirs |
| Android | The folder with the camera's photos, or single photos and files. [Samsung's own browser cannot choose folders](https://caniuse.com/input-file-directory), Chrome and Firefox can |
| iPhone, iPad | Photos and videos picked in Photos, and files. [Folders from iOS 18.4 on](https://caniuse.com/input-file-directory) |
| Contacts of any of them | The address book saves them as a `.vcf` file. On an edition with an address book they appear there one by one; on the others the file goes to Documents |
| Bookmarks | As the HTML file that every browser can save. It goes to Documents: Crumpet Browser cannot read it yet |
| Another device with Crumpet OS | The same ways. Once there is an app for backups, a line leads to it, for files and contacts |

## What cannot, and why

| | |
|---|---|
| Passwords | On purpose. They are never asked for. The usual lists that browsers and password managers save are recognised and not sent. An unusual one can slip through, but goes only to this device |
| Apps and programs | They are made for the other system |
| Chats, text messages, calls, calendars, notes | A browser cannot reach them. If their app can save a file, that file can come |
| Settings, saved games, sign-ins | The same |
| Bought films, books and music with copy protection | They open only where they were bought |
| What is only in a cloud | It is not on the old device. OneDrive's files are fetched by Windows when they are read, the others have to be downloaded there first |

## What it promises

- **The old device stays as it is.** A browser lets a page read what someone chose, and nothing else.
- **Nothing is ever replaced here.** A file that is there already is recognised by its size and date, or by
  what is in it, and not kept twice. A different one with the same name becomes "Letter (2).txt".
- **"Arrived" means it is on the disk**, with its name. After a power cut there is the whole file or none.
  Whoever starts over gets only what is missing. A single large file starts from its beginning, and what
  a power cut left of it is taken away when Move in is opened again.
- **1 GB of the disk always stays free.** What does not fit is said before anything is sent.
- Dates stay as they were.

## Who can bring something

- Only who sees the screen: the code has eight characters, works once, and only while it is shown, at
  most ten minutes. After that one device is let in and no other, until it is let go.
- All of it is sealed the way [Phone as remote](../remote/README.md) does it, with the same files
  (`remote/src/seal.h` describes how).
- It listens only while the app is open, and only to addresses on the device's own networks. Pages from
  elsewhere and programs on this device itself are turned away.
- What comes is only put away: never opened, never made a program. It cannot leave its folder, nor get
  right into the home folder or into hidden ones there, where programs keep their settings.
- What the old device calls itself is not shown, only which kind it is.

**What this does not protect against:** the page comes over plain `http`, as for the remote. Someone who is
already on the home network and can take this device's place there could hand out a changed page.

## How it is made

| | |
|---|---|
| `src/door.cpp` | Gives out the page, shows the code, lets one device in |
| `src/guest.cpp` | What that device may say |
| `src/keeper.cpp` | Writes things down, in a thread of its own |
| `src/place.cpp` | Which folder, which name, and contacts one by one |
| `page/` | What the old device gets. `sort.js` decides what comes and where it belongs |
| `ui/Main.qml` | What the new device shows, with the home screen's lists and colours from `home/ui` |
| `words/` | The texts of both, in eleven languages besides English |

It is written for Crumpet OS and is under the Apache License 2.0 like the rest. Its libraries are those of the remote.

There are programs that turn a Windows computer into a Linux one where it stands, such as
[Operese](https://codeberg.org/faketri/operese) (AGPL-3.0). They change the old device, and read only one
kind. A page reads all kinds.

To try it on a computer, with a browser on the same one:

```sh
cmake -S movein -B /tmp/movein -G Ninja && cmake --build /tmp/movein && ctest --test-dir /tmp/movein
DESTDIR=/tmp/there cmake --install /tmp/movein && cp -r home/ui /tmp/there/usr/local/share/crumpet-home/
/tmp/movein/crumpet-movein --from /tmp/there/usr/local/share/crumpet-home --only 127.0.0.1
```

`CRUMPET_EDITION=tv`, `phone` or `desk` shows how it looks there.

## Not tried yet

- Any real Windows, Mac, Android, iPhone or Chromebook. It was tried with Chromium on Linux, which said it
  was another one. So what their pickers show, how fast Wi-Fi carries it, and whether a phone that locks
  its screen goes on by itself is not known. Keeping the page open is what it asks for.
- The library of Photos on a Mac, chosen as a folder.
- Contacts in the phone edition's own address book. That it reads one contact from each file is from
  its source ([KPeopleVCard](https://invent.kde.org/pim/kpeoplevcard)).
- The translations were not read by native speakers. The names of menus in other systems (such as "Export
  Unmodified Original") are from memory in most languages.
