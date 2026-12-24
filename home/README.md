# Crumpet's own home screen for the TV

An early version, to try beside Plasma Bigscreen, which is still what a TV starts into. Open
"Crumpet's own home screen" there to change over. Settings > Home screen leads back.

![The home screen](pictures/home.jpg)

## What it does

| Press | On the home screen | In an app |
|---|---|---|
| Arrows, OK | Move and open | The app's |
| Hold OK, or Menu | More choices for this app | The app's |
| Back | Return to the last app | The app's |
| Home | Go to the first app | Go to the home screen, the app stays open |
| Hold Home | Quick menu | Quick menu over the app, which goes on playing |
| Volume, mute | Work everywhere | Work everywhere |

![The quick menu over Crumpet Browser](pictures/quick-menu.jpg)

A game controller does the same, with its middle button as Home. On a keyboard Home is the
Windows key, and with the space bar it opens the quick menu.

After the system went back a version, or when an added package holds an update back, a line above the
apps says so until it was read. OK on it says more, and what can be done.

It has pages for Wi-Fi, sound, resolution, time zone and updates, so a remote is enough for
these.

## Making it yours

How it looks and what a key does is in `ui/`, in plain files that the device reads when it
starts. Copy one from `/usr/share/crumpet-home/ui` to `~/.local/share/crumpet-home/ui`, change it,
and sign in again. `Look.qml` has all colours and sizes. If a changed file does not work, all of
the shipped ones are used and a message says so. After an update, a copied file stays as it was
copied: compare it when something looks wrong.

## How it is made

KWin, KDE's window manager, runs unchanged and draws every window. The home screen is an
ordinary program beside it, so an app that crashes does not take it along.

| Folder | What is in it |
|---|---|
| `src/` | What knows the device: apps, windows, keys, controllers, sound, network. `decide.cpp` has what can be decided without any of them, and the tests |
| `ui/` | What is on the screen |
| `session/` | What the TV signs in to, and choosing between this and Bigscreen |

It is written for Crumpet OS and holds no code from Plasma. The libraries it uses are Qt and KDE
Frameworks, under the LGPL.

If it stops by itself it is started again, the second time without the person's own files. After
four times in a short while, Bigscreen comes back.

Two things in KWin decided how it is built:

- An app must keep the keyboard while the quick menu is over it. Crumpet Browser, and others,
  stop playing when they lose it. So the menu never asks for the keyboard: it borrows the keys it
  needs as global shortcuts while it is open.
- KWin raises a full-screen window when anything else of the same program is used. So the home
  screen is a window without a frame that fills the screen, and not a full-screen one.

## Trying a change

On Arch, with the packages under `BuildPackages` and `Packages` in `mkosi.profiles/tv/mkosi.conf`:

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
build/crumpet-home --ui ui    # inside a Plasma or KWin session
```

KWin only tells an installed program about other windows, so "Open now" stays empty this way.

## Not there yet

- Hidden Wi-Fi networks, and those that need a name as well as a password, cannot be joined.
- Tried in virtual machines only: no real TV, remote, controller or graphics card.
- Remotes over HDMI (CEC) and Bluetooth: neither can be set up here. Bigscreen has CEC.
- Only in English.
- The screen goes dark when nobody is there, but is not switched off.
- No search, and nothing from inside apps on the home screen.
- No parental lock, and only one person per device.
- Text fields in apps other than Crumpet's get no on-screen keyboard.
