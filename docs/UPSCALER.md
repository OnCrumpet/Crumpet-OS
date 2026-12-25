# Sharper video

Streaming services give a browser on Linux 1080p at most, and a 4K screen has four times as many
pixels. The browser fills in the rest in the plainest way there is, which looks soft. The
upscaler does it better, with a small trained network.

It is off until someone switches it on: on the TV in Settings, "Sharper video", which is under
"Picture" on Crumpet's own home screen; on the desk in
System Settings, under Desktop Effects. The phone does not have it.

## What it does and does not do

It is an effect in KWin, the program that puts every window on the screen (`upscaler/`). It takes
the browser's window as it was about to be drawn, and draws it sharper. It keeps no picture, sends
nothing anywhere, and does not touch the browser, the stream or its protection. The resolution
the service sends stays what it is.

Only a window that passes all of these is enlarged:

| It has to | Because |
|---|---|
| be a browser: Crumpet Browser, Firefox, Chromium or Chrome | games and other programs are left alone |
| be full screen, in front, on a screen at least 3000 pixels wide | below that 1080p fits as it is |
| change at least 18 times a second for a second, over a third of its size | that is a video and not a menu |
| not be HDR, and not say that it is a game | the networks have only learned ordinary pictures |

Within the window, only what the browser enlarged is drawn anew. The effect first takes the
browser's enlargement back, which can be done exactly, and enlarges that again the plain way. Where
the result is not what is on the screen, there is something sharper than 1080p: a menu, subtitles
or real 4K. That stays as it is.

## When the graphics chip is too slow

The effect measures on the chip how long each picture takes. A filter may use 60% of the time from
one picture of the video to the next, as the chip also draws the browser and the desktop. If it
takes longer, the next one gets its turn, and after the last the video plays as it always did.
It has its first answer after some seven pictures, so on a slow chip a video can stutter for a
few seconds when it starts. The effect needs the chip to have a clock for this
(`GL_EXT_disjoint_timer_query`) and is not offered without one.

| Filter | What it is |
|---|---|
| `fsrcnnx` | [FSRCNNX 8-0-4-1](https://github.com/igv/FSRCNN-TensorFlow), a small network. LGPL-3.0-or-later |
| `anime4k` | [Anime4K Upscale S](https://github.com/bloc97/Anime4K), a smaller one. Not only for anime. MIT |
| `lanczos` | The usual way to enlarge well, without a network |

Milliseconds a picture took at 4K on an Nvidia RTX 2080 Ti, video of 60 pictures a second, on 2026-12-24:

| Filter | Chip held at 1350 MHz | Held at 300 MHz |
|---|---|---|
| `fsrcnnx` | 2.4 to 2.9 | 16, too slow |
| `anime4k` | 1.0 to 3.4 | 7.9, given up too |
| `lanczos` | 0.6 | 5.2 to 8.5 |

Left to choose its own speed, the card slows down to save power and takes longer, up to 9.6 ms, so the
number alone says little about how fast a chip is. No chip like those in small boxes has been measured.

The 60% is a choice and has not been tuned on real devices. A filter that was too slow is tried
again after ten minutes, with the next video or after a pause.

## Settings

In `~/.config/kwinrc`, under `[Effect-crumpet_upscaler]`:

| Key | Means |
|---|---|
| `SideBySide` | `true` shows the left half as it was and the right half sharper |
| `Filters` | The filters to use, best first |
| `Apps` | The programs whose video is enlarged, by their window class |
| `Share` | How much of the time from one picture to the next a filter may use, in percent, 60 |
| `SmallestScreen` | The width in pixels from which it works, 3000 |

`busctl --user call org.kde.KWin /Upscaler io.github.oncrumpet.Upscaler state` prints what it is
doing, how many milliseconds a picture took, and why it leaves the window in front alone. The
settings page tells KWin when something changed. After changing the file by hand, run
`busctl --user call org.kde.KWin /Effects org.kde.kwin.Effects reconfigureEffect s crumpet_upscaler`.

## What to know when changing it

- It uses KWin's own classes, which change with every version. `upscaler/build.chroot` compiles it
  while the image is made, with the KWin of that image. When someone moves to Arch's newest
  packages and KWin has changed, KWin does not load it, and video plays as it always did.
- `make-filters.py` turns the networks into steps for the graphics chip. `fetch-apps.sh` gets
  the networks and checks their sums.
- `pace.h` decides when and with which filter. `test.cpp` tests that, at every build.
- `tools/checks/all/upscaler.sh` plays a made-up video in the finished image, looks if it is
  noticed, and compares a picture made by each filter with the plain one.

## Known gaps

- A game that is streamed in the browser looks like a video, so it gets the delay of the filter
  too: as long as a picture takes. Switch it off for that.
- 720p, or video that does not fill the screen's width or height, gets less out of it.
- With the effect on, KWin draws every picture itself and cannot hand the video straight to the
  screen. That costs some power.
