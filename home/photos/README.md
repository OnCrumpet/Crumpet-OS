# Crumpet Photos

Photos and home videos on the TV, with a remote. They come from this device, where a phone can
send them, or from a USB stick, a memory card or a disk that is plugged in. Nothing is changed
or sent anywhere, and only what you put on the home screen is copied.

"Crumpet Photos" is a working name.

![Albums on a USB stick and on the device](../pictures/photos-albums.jpg)
![One album](../pictures/photos-album.jpg)

## What it does

| Press | Albums | One album | One photo | A video |
|---|---|---|---|---|
| Arrows | Move | Move | The one before, the next | Left and right: ten seconds, more when held |
| OK | Open | Open, or play the video | Slideshow, larger, turn, settings | Stop, go on. Stopped: left and right show one picture after another, up makes it larger, down hides the buttons |
| Hold OK, or Menu | | Slideshow from here, turn, go to a month | The same buttons | |
| Play | | Slideshow from here | Slideshow | Stop, go on |
| Back | Leave the app | Albums | The album | Where it was started |

A game controller does the same. Made larger, a photo or a stopped video is moved with the arrows,
OK makes it larger still, and Back shows all of it again. The fast keys of a remote always go ten seconds.
In a video with several kinds of sound, or with subtitles, Down and Down again, or Menu, lets one choose.

- **From a phone:** with no photos there yet, one press opens [Phone as remote](../../remote/README.md),
  which takes them from a phone. A child does not get that button, as that app lets phones in.
- **Sticks** show up by themselves, before what is on the device. They are opened for reading only,
  so one can be pulled out at any time without harm. When the app closes, other programs can write to them.
- **On this device** it looks in Pictures, Videos, Downloads and DCIM.
- **Albums** are the folders. The numbered folders of a camera are one album.
- **Dates** come from the photo itself, then from its name (messengers take the date out of a photo,
  but leave it in the name), then from the file.
- **A video is called by its name**, or by its date if a camera, a phone or a messenger made up the name.
- An iPhone's "live" photo is shown once, without its short film. So is a raw file beside its JPEG.
- **Turning** a photo is remembered on this device. The file stays as it is.
- **Behind the home screen:** "Put on home screen" makes a copy of the photo for it, as large as the screen. The photo itself stays as it is.
  A child does not get that button.
- After ten minutes without a press, a photo becomes a slideshow, as a still picture can burn into a screen.

What was seen of a stick is only kept in memory, and gone when the app closes. For a turned photo, a
code made from its name and size is kept in `~/.config/crumpet-photos.conf`.

Other programs can open a photo, a video or a folder with it: `crumpet-photos FILE`.

An app of ours can play a video in its own name with `src/film.h`: from any moment, and it hears how
far the video got. The home screen then shows that app as the one that plays.

## How it is made

| Program | What it does | What it links |
|---|---|---|
| `crumpet-photos` | Everything on the screen. Opens JPEG, PNG, GIF and WebP | Qt and KWindowSystem, under the LGPL |
| `crumpet-photos-open` | Plays videos, and opens HEIC (iPhone), AVIF, JPEG XL, TIFF and raw photos | Qt, and at run time FFmpeg and libheif |

There are two for two reasons:

- **Licences.** Arch builds FFmpeg under GPL-3.0-only, and its libheif needs x265, which is
  GPL-2.0-or-later. All of this is GPL-3.0-only now, so one program would be allowed. With two, the
  app itself stays free to get another licence later.
- **Files from strangers.** A broken or hostile file stops the small program, and the app says that
  this one cannot be opened.

Pictures of videos in the grid are made by the `ffmpeg` command, for the same reasons.

`words/` has the texts in the eleven languages besides English that the home screen speaks. A test fails when one is missing.

`src/read.cpp` has what can be told without a screen or a stick, and `tests/` tests it. What is on
the screen is in `ui/`, and uses the colours, letters and lists of the home screen in `../ui`.

## Not there yet

- Tried in a virtual machine only: no real TV, remote, controller, stick or graphics card, and no
  photos straight from a phone.
- No search, no faces, no favourites, no deleting and no copying from a stick to the device.
- Phones and cameras plugged in by cable are not shown, only what looks like a disk.
- Encrypted sticks are not opened.
- Moving pictures (GIF, WebP) stand still. HDR photos are shown as ordinary ones.
- A slideshow has no music.
- One picture after another takes longer in films that store a whole picture only every few seconds.
- Films from camcorders (`.mts`) and DVDs (`.vob`, `.mpg`) cannot be stepped through: Qt finds only some of their
  pictures. There the left and right keys go ten seconds, stopped too.
- In some other films a step leaves out the one or two pictures before a whole one.
- With sound that goes on after the last picture, the screen is black for a moment when one steps past it.
- Subtitles in a file of their own beside the video (`.srt`) are not shown. A video begins with its first sound and
  without subtitles, whatever was chosen last time. Subtitles that are pictures, as on DVDs and Blu-rays, were not tried
  and probably stay empty.
- Of a video that is made larger, only the picture it stopped at can be seen.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
