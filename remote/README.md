# A phone as remote

A working name: Crumpet Remote. Open "Phone as remote" on the TV and scan the code with a phone. The
phone's own browser becomes remote, keyboard and touchpad, and sends photos and files. There is
nothing to install on the phone, no account and no server: the two talk over the home network.

![What the TV shows](pictures/tv.jpg)
![What the phone shows](pictures/phone.jpg)

## What it does

| Page on the phone | What it is for |
|---|---|
| Remote | Arrows, OK, Back, Home, Menu, playing and volume. Holding a button works as on a remote |
| Touchpad | Moves the pointer. A tap clicks, two fingers scroll, tapping and then sliding drags |
| Type | Every letter goes to the TV as it is typed, in any language, also what the phone corrects or what is spoken to it |
| Send | Photos and videos go to "From phones" in Pictures and Videos, anything else to Downloads. With Crumpet's photo viewer on the TV, a photo or video can be shown there at once. A web address opens in Crumpet Browser on the TV |

A computer opens the same page: type the address and the code that the TV shows. It starts at "Send", and
photos, files, whole folders and links can be dragged onto it. What was in folders arrives without them, all
in one place.

A phone is paired once. After that it can open the same address, or its bookmark, at any time. The TV
lists the phones that were paired and can forget each of them.

## Who can steer the TV

- Only a phone that was paired by someone who saw the screen. The code has eight characters, works
  once, and only while it is on the screen: at most ten minutes.
- The code is in the part of the address that a browser never sends. The phone proves that it
  knows it, and gets a key of its own, which nobody else on the network can read.
- Everything between the two is sealed, with new keys each time they meet. Someone who listens in
  on the network sees neither what is typed nor what is sent, and cannot send it again.
- Nothing listens on the network until a phone is paired or the code is on the screen, and only
  other devices on its own network are answered. Web pages from elsewhere are turned away.
- The phones' keys are in `~/.var/app/io.github.oncrumpet.remote`. Flatpak shows that folder to no
  other app, not even to one that may read the home folder, unless it is given that folder by name or
  was made with the same ID. `flatpak uninstall --delete-data` without an app takes the folder away;
  then phones have to be paired again.
- Phones keep one address for the TV. If another program has taken it, the TV says so and uses no
  other one.
- Only web addresses are opened (`http` and `https`), at most one a second from each page, and only for a paired phone.
  They open in Crumpet Browser as an app of its own, so for a child it is as if the browser had
  been opened in any other way: the home screen closes it if the child may not have it.
- If a phone falls silent with a button held, the button is let go after 0.7 seconds.
- Files are only put away. They never replace one that is there and are never opened by
  themselves: only the phone that just sent a picture or a video can ask to show it. They are not
  taken if less than 1 GB of the disk would stay free.

**What this does not protect against:** the page itself comes over plain `http`, because a TV has no
certificate that a phone would trust. Someone who is already on the home network and can take the
TV's place there, not only listen, could hand the phone a changed page. A paired phone can do
what someone with a keyboard at the TV can do. A program on the TV that is not in a sandbox can press
keys itself, and read the phones' keys.

## How it is made

| Folder | What is in it |
|---|---|
| `src/` | The program on the TV. `seal.h` describes how the two talk, `visit.cpp` what a phone may ask for |
| `page/` | What the phone gets: one page, its script and `nacl.js` |
| `ui/` | What the TV shows |
| `words/` | The texts of both in other languages |
| `session/` | Its entry, and what starts it with the session once a phone is paired |

Keys and the pointer go through KWin's own way for such programs (`org_kde_kwin_fake_input`), so
they work in every app, on this home screen and in Plasma Bigscreen. KWin 6.8 lets every program outside
a sandbox do this; one in a sandbox, such as a Flatpak, may not.

It is written for Crumpet OS and is GPL-3.0-only like the rest. The libraries are Qt (LGPL), libqrencode
(LGPL), libsodium (ISC) and libxkbcommon (MIT). `page/nacl.js` is TweetNaCl.js 1.0.3 as published on
npm (`nacl-fast.min.js`), which its authors gave to the public domain.

## Languages

The TV's side speaks the language of the device, the page that of the phone, of the twelve that the
first setup has. `words/` has a file for each, and the tile's name is in the entry in `session/`. A test
fails when a text is missing. The translations were written by Claude, and nobody who speaks these
languages has read them yet.

## Trying a change

On Arch, with the packages under `BuildPackages` and `Packages` in `mkosi.conf`,
`mkosi.profiles/tv/mkosi.conf` and `mkosi.profiles/tv/mkosi.conf.d/remote.conf`:

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
build/crumpet-remote --data . --only 127.0.0.1    # and open that address in a browser here
```

## Not there yet

- Tried with Chromium set to the size of a phone and with KWin in a container. **No real phone, iPhone
  or TV yet**, so how it feels, and what Safari does, is not known.
- When the router gives the TV another address, the code has to be scanned again.
- If the connection drops just after a file arrived and before the phone hears of it, the phone sends it
  again, and there are two.
- It cannot wake a TV that sleeps, and does not work on a guest network that keeps devices apart.
- The phone's own "Share" menu does not list the TV: browsers offer that only to pages that come over
  `https`. A link has to be copied and put into the page.
- If a grown-up's browser or photos stayed open behind a child's home screen, what a phone sends there can be
  seen for a moment before the home screen puts it back, and heard after that.
- Dragging was tried with Chromium on Linux only, not with Safari, Firefox, Windows or a Mac.
- A phone does not see which app is open or what is playing.
