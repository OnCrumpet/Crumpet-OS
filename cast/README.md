# Cast to this TV

A phone or computer on the same network shows films, music, photos or, from a computer, its whole
screen on the TV. There is no account and no server.

![How to cast](pictures/tv.jpg)
![The question at the TV](pictures/question.jpg)

## What works from where

| From | How | Tried with |
|---|---|---|
| Windows | Right click on a file, "Cast to Device" (DLNA) | A program that asks in the same way. Not Windows itself |
| Android | The cast button of an app that knows DLNA or FCast: Grayjay for videos from the web, BubbleUPnP or [CastLab](https://f-droid.org/packages/app.fedilab.castlab/) for one's own | The same. Not the apps |
| Mac, Linux | [Go2TV](https://github.com/alexballas/go2tv) (DLNA), on Flathub too. It finds this TV by itself | Its command line program 2.10.1 on Linux, with FLAC and WAV. Not its window, and not on a Mac |
| Windows, Mac, Linux | FCast Sender, also for the whole screen with sound | GStreamer's own sender for the screen. Not FCast Sender |
| iPhone, iPad, any phone | "Phone as remote" sends photos, films and files, without an app ([more](../remote/README.md)) | See there |

The page on the TV names one way for each device, and none of the protocols: invented people of our AI
audience did not know what to do with "DLNA" and "FCast".

A song arrives as it was sent: nothing is packed again on the way, and the TV shows under its name what came,
such as "Sent as FLAC, 44.1 kHz, 16 bit". At full volume the player hands it to PipeWire with all its bits and samples. PipeWire then
converts it to the rate of the output, which is 48 kHz. It
could follow the song (`default.clock.allowed-rates`), but PipeWire's own manual, pipewire.conf(5), leaves that off
"because of various kernel and Bluetooth issues", and so do we. Seen with Go2TV, FLAC of
96 kHz and 24 bits and WAV of 44.1 kHz, and an output that is not a real device.

What does not work, and why:

- **Netflix, Disney+, YouTube's cast button and most Android apps.** They use Google Cast, whose senders
  [ask the TV for a certificate that Google gave its maker](https://chromium.googlesource.com/openscreen/+/refs/heads/main/cast/sender/channel/cast_auth_util.cc).
  The apps or websites have to be opened on the TV itself.
- **The screen of an iPhone, iPad or Mac over AirPlay.** The free program for it, UxPlay, says that the
  legal status of the part for Apple's FairPlay
  [is unclear](https://github.com/FDH2/UxPlay#disclaimer). The maintainer decided on 24 December 2026 to
  leave it out for now. A Mac can use FCast Sender. Whoever adds it also changes the answer `airplay` in
  [Help](../home/help/answers/5-apps.json), which says no: its check cannot notice.
- **The screen of an Android phone, with what is built into it.** That is Google Cast, or Miracast, which
  needs a Wi-Fi card that can do Wi-Fi Direct. The free receivers for it that we found are not maintained.
  The free app CastLab sends the screen as a film over FCast or DLNA. By its source that should
  work here. Nobody has tried it yet.

## Who can show something

- Nothing is shown before someone at the TV said yes. The question gives the name that the sender
  says it has, which may be a lie, and its address. OK does nothing for the first 1.2 seconds, in case
  someone was just pressing it.
- A yes is for that address, until it was not used for two hours (a film that plays counts as use),
  the TV's network changed or was gone for half a minute, or someone chooses "Ask again about everyone who was allowed". A no
  lasts ten minutes.
- While something else is on the screen, a question only sends a note. It never comes over a film.
- While a child has the TV, everything is refused, and what is shown ends within some seconds
  when a child takes over. No answer from the service that knows ([more](../docs/FAMILY.md)) counts as a
  child.
- The exception: with the PIN, a grown-up can let a phone show something to the child who has the TV
  ([more](../docs/FAMILY.md)). Nobody who was allowed before is allowed then. The first yes on this page is
  the only one, since the child may be the one who presses OK later, and the page changes no settings.
  A tablet that a grown-up allowed for good comes in without a question, and no other can ask then.
  Whoever is allowed can show anything. It ends by itself, and what is shown ends with it.
- It listens only while its page is open or something is shown, unless someone turns on "Also be ready
  when this page is closed". The first time that someone allows a device, or closes the page after that, it asks whether to, with
  "Yes" chosen at first, and what was allowed starts after the answer: nearly everyone who tried it expected the phone to find the TV, and nothing is shown without a
  second yes. The first setup asks the same with "No" chosen at first, as nobody wanted to cast yet, and a no there
  changes nothing: the question here still comes. Settings > Network on the home screen has the switch too. A yes
  there counts at once, a no after ten seconds or when what is shown ends (`home/src/casting.h`). A child is not asked. Only addresses on the device's own networks are answered.
- Others on the network learn that the TV is there and its name, but not what is shown.
- News about the film goes only to the address that asked for it, so nobody can use the TV to knock on
  other doors (a [known fault](https://nvd.nist.gov/vuln/detail/CVE-2020-12695) of many such devices).

Films come from strangers' servers and are the likeliest way to break in. So mpv, which plays them, runs
locked in with bubblewrap: it has the network, the graphics card, the sound, the list of fonts and one window,
but not the person's files, the session's D-Bus or a way to press keys. Its sound goes through a sound
service of its own that only plays: the one of the session loads whatever a program names. KWin gives it a connection of its own
that it treats like that of a Flatpak (`security-context-v1`).

**What this does not protect against:**

- DLNA and FCast send everything unprotected. Whoever listens in on the home network can see what is
  shown.
- Whoever takes over the address of a device that was allowed can show things too, until the yes ends.
- The locked-in player can reach the network, as it has to. Films from the TV's own address are refused, but
  a name or a server elsewhere can still lead there.
- Whoever was allowed can have the TV fetch from any address in the house, such as the router's. It shows
  what it got only on the TV.
- The player's own sound service can still see what else plays, end it, and mute the TV.
- A TV that changes to another network within half a minute, and gets the very same address there, takes it
  for the old one. A yes then counts for whoever has the allowed address there.
- Someone on the network can bring the question up again and again from new addresses.

## Between the yes and the film

It can take seconds until there is a picture. The page then says that it is loading what was sent, and so
does the player's window, which is black until then. Back stops it. OK does nothing yet, or whoever presses
it again to hurry the film would pause it. "Ask again about everyone who was allowed" is there too, since
someone who was let in could keep the TV loading.

A film that has not begun after three minutes is given up, a computer's screen after 40 seconds. The
message speaks of apps for paid films only when it came from the web, not from a device in the house.

## The remote while something plays

| Key | What it does |
|---|---|
| OK | Pauses and goes on. As long as it is paused, the TV says so, where the film is, and what the other keys do |
| Left, Right | Ten seconds back or on, and further while held down. With a film, Left also says that Up repeats a part, until someone has used that. The TV says so at once, before the picture follows. Where the sender can only send a film from start to end, it shows just the place |
| Rewind, Forward | The same with thirty seconds |
| Up | Repeats a part: once where it begins, once where it ends, and a third time to stop that. With a song, which has no picture, what it does stands there all the time, except where mpv knows no length: radio, and some kinds of song from a sender that can only send from start to end. If the sender can only send the film from start to end, a part longer than what the player keeps (50 MB) is refused |
| Down | Changes the subtitles |
| Back | Ends it |

Known gap: on a live channel, a part so long that its beginning is gone from the channel and from what the
player keeps stands still at its end, until Up ends the repeating.

## How it is made

| File | What it does |
|---|---|
| `src/door.cpp` | Listens, is found (SSDP, mDNS), and turns away what is not from here |
| `src/dlna.cpp`, `src/fcast.cpp` | The two ways to ask |
| `src/guests.cpp`, `src/kids.cpp` | Whether it may |
| `src/stage.cpp`, `src/player.cpp`, `src/cell.cpp` | What is shown, and mpv, locked in |
| `src/rules.cpp`, `src/xml.cpp` | What needs no connection, and is tested alone |
| `ui/`, `words/`, `session/` | The page, its other languages, its entry and the keys of a remote |

It is written for Crumpet OS and is under the Apache License 2.0 like the rest, with Qt (LGPL). mpv, GStreamer and
bubblewrap are programs of their own, used as Arch ships them. "FCast" is a trademark of FUTO, so it only
says what this works with.

The translations were written by Claude, and nobody who speaks these languages has read them yet. What
Windows calls its menu entry in them is a guess.

## Trying a change

On Arch, with the packages under `BuildPackages` and `Packages` in `mkosi.conf`,
`mkosi.profiles/tv/mkosi.conf` and `mkosi.profiles/tv/mkosi.conf.d/cast.conf`:

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
mkdir -p /tmp/cast && cp -r ui words session/*.conf /tmp/cast
build/crumpet-cast --data /tmp/cast --only 127.0.0.1    # answers only senders on this computer
```

## Not there yet

- With a cable and Wi-Fi at once, one of them coming or going ends the film, and everyone is asked about
  again. That is the safe side, but a weak Wi-Fi would make it annoying.
- **No real phone, Windows, Mac or TV yet.** It was tried in a container with KWin and no graphics card,
  where the live screen comes in 0.2 seconds late but is drawn too slowly to judge it.
- The sound of a phone over Bluetooth, which would also bring music from an iPhone.
