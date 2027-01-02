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
| `ear/` | Turns the screen off at the ear during a call, in Plasma Mobile too ([how](ear/README.md)) |
| `emergency/` | Emergency calls from the lock screen, in Plasma Mobile too ([how](emergency/README.md)) |
| `weather/` | The weather app, which works in Plasma Mobile too, and the weather under the time on the home screen |
| `session/` | How it is started and chosen, and what KWin and KDE's apps are told |

Apps, windows, sound, network and notifications are the TV's, in `../home/src`. Colours and texts
are in `../home/ui`.

## Moving about

- Swipe up from the line at the bottom: home. Rest on the way: all open apps. Push one up to close it.
- Swipe along that line: the app before, and back.
- Pull down from the top: quick settings and notifications.
- Swipe up on the home screen: all apps, with a search field. Hold an icon for more, or to move it.
- Who sees the home screen for the first time is shown the swipes and tries each one. **Skip** leaves that, and
  **Practise the swipes** in the settings of the home screen brings it back.
- Press the power button to lock, hold it to turn off or restart.
- Hold the phone on its side and the screen turns. **Turning** in the panel from the top [locks it](../docs/TURNING.md).

## The weather

Choose a town in the app **Weather**. Its settings can put the weather of the first place on the home
screen, under the date. The names of towns are on the phone, so what is typed is sent to nobody. Who is asked for
the forecast, and what they are told, is in [the TV's README](../home/weather/README.md): the phone's app is
made of the same parts, and shows them its own way. The clock that keeps timers on a TV only
looks after the forecast here, as KDE's clock has the timers and alarms.

## Making it yours

Copy a file from `/usr/share/crumpet-home/phone` to `~/.local/share/crumpet-home/phone`, change it, and
sign in again. New files work as well. `~/.local/share/crumpet-home/ui/Look.qml` changes the colours.
If a file does not work, all changes are left out and a message says so.

## Languages

The interface and the lock screen speak the twelve languages of the first setup, and Arabic from right
to left. Another one chosen in Settings shows at once, on the lock screen from the next time on, and
in an app when it is opened again. `words/` has the texts that only a phone has, one file for each
language; the others are the TV's, in `home/words` and `home/setup/words`. The lock screen has files
of its own in `lock/words`. A test fails when a text is missing. The translations were written by
Claude, and nobody who speaks these languages has read them yet.

## If it breaks

It is started again when it stops by itself, from the second time without the person's own files.
After four times within a minute, Plasma Mobile comes back.

## Trying it without a phone

`cmake -S phone -B build -G Ninja && cmake --build build && ctest --test-dir build` builds and tests it.
`crumpet-phone --from FOLDER` takes `phone/` and `ui/` from another folder.

## What is not there yet

- It was tried with pretend touches, in a container and in a virtual machine. On no real phone.
- A swipe opens the lock screen until someone chose a PIN for it, in the first setup or in Settings.
  `crumpet-os-protect` keeps that PIN. Every image build types a wrong one and the right one.
- Calls and messages come from KDE's apps. A call that rings stays at the top until someone takes it,
  and opens the telephone over the lock screen. Every image build tries both with a pretend modem.
  The lock screen opens [emergency calls](emergency/README.md), which no real phone has tried yet.
- An alarm of KDE's clock opens over the lock screen, which was tried in a container without sound.
- Torch, brightness, battery and Wi-Fi depend on parts the test machine lacks, and were not seen
  working in this interface.
- Bluetooth was tried with a stand-in for it, not with real devices.
- A locked phone goes dark after half a minute without a touch, or a minute and a half after a call, but it does not go to sleep by itself.
- No mobile data or flight mode.
- No real phone has a file about its [camera hole](../docs/PHONE-SCREENS.md#holes-for-cameras) yet.
- Turning with the phone was tried with a pretend sensor ([how](../docs/TURNING.md)).
- The keyboard cannot write Hindi, Chinese, Japanese and Korean yet.
- What the system itself says when a PIN is not taken is in English.
