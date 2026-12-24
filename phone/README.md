# Crumpet OS's own phone interface

An early version, to try. The phone edition starts Plasma Mobile until someone chooses this one:
open **Crumpet's own home screen** in Plasma Mobile. To return, open Settings, Home screen, **Go back
to Plasma Mobile**. From a terminal it is `crumpet-phone-switch crumpet` or `plasma`.

KDE's window system, KWin, is used unchanged. What is here is written for Crumpet OS.

| Folder | What it is |
|---|---|
| `ui/` | What one sees: home, all apps, open apps, quick settings, settings. Plain QML files |
| `src/` | What the files in `ui/` ask of the phone: swipes, battery, brightness and torch, power button |
| `keyboard/` | The on-screen keyboard. It is KWin's input method, so it works in every app and session |
| `lock/` | What KDE's screen locker shows |
| `session/` | How it is started and chosen, and what KWin and KDE's apps are told |

Apps, windows, sound, network and notifications are the TV's, in `../home/src`. Colours and texts
are in `../home/ui`.

## Moving about

- Swipe up from the line at the bottom: home. Rest on the way: all open apps. Push one up to close it.
- Swipe along that line: the app before, and back.
- Pull down from the top: quick settings and notifications.
- Swipe up on the home screen: all apps, with a search field. Hold an icon for more, or to move it.
- Press the power button to lock, hold it to turn off or restart.

## Making it yours

Copy a file from `/usr/share/crumpet-home/phone` to `~/.local/share/crumpet-home/phone`, change it, and
sign in again. New files work as well. `~/.local/share/crumpet-home/ui/Look.qml` changes the colours.
If a file does not work, all changes are left out and a message says so.

## If it breaks

It is started again when it stops by itself, from the second time without the person's own files.
After four times within a minute, Plasma Mobile comes back.

## Trying it without a phone

`cmake -S phone -B build -G Ninja && cmake --build build && ctest --test-dir build` builds and tests it.
`crumpet-phone --from FOLDER` takes `phone/` and `ui/` from another folder.

## What is not there yet

- It was tried with pretend touches, in a container and in a virtual machine. On no real phone.
- A PIN needs `crumpet-os-protect`, which is not in the image yet. Until it is, a swipe opens the lock
  screen and Settings has no page for a PIN. It was tried in the container with a draft of it.
- Calls and messages come from KDE's apps, once the image has them. A call that rings stays at the
  top until someone takes it, which was tried with a made-up one. Whether it shows over the lock
  screen was not tried, and there is no button for emergency calls.
- Torch, brightness, battery and Wi-Fi depend on parts the test machine lacks, and were not seen
  working in this interface.
- Bluetooth was tried with a stand-in for it, not with real devices.
- A locked phone goes dark after half a minute without a touch, or a minute and a half after a call, but it does not go to sleep by itself.
- No mobile data, flight mode or turning with the phone. Only in English, but for the keyboard.
