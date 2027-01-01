# The repair screen

What someone sees when Crumpet OS does not start as it should. It works with a TV remote, a finger, a
game controller, a mouse or a keyboard, and needs no second computer.

## When it comes

| What happened | Where it runs | What happens if nobody presses anything |
|---|---|---|
| The system partition cannot be opened | In the start file's small system, before the real one | After a minute it goes back to the version before, or to the other one |
| The data partition cannot be opened, or systemd gave up for another reason | In the real system | It starts again after five minutes |
| The home screen did not come up within four minutes | In the real system | It starts again after five minutes |
| Three starts in a row were cut off before the home screen | In the real system, before the home screen | It starts as usual after two minutes |

The last one is also the way to open it on purpose: pull the plug during three starts in a row.

Without a screen it does what the last column says, except that it does not wait before going back.

A new version on trial never shows it. That one goes back by itself ([docs/UPDATES.md](../docs/UPDATES.md)).

## What it offers

| Choice | What stays |
|---|---|
| Start again | Everything |
| Use a fresh home screen | Files, apps and their sign-ins. The settings of the desktop itself are moved to `.before-repair` in the home folder, not deleted. Which home screen it is and how the screen locks do not change |
| Make room, when the disk is full | Files, and what apps know. Their caches go |
| Repair the storage | Files. What was saved in the last minute before the problem may be missing |
| Go back to the version before, or use the other version | Files |
| Look for a newer version | Files |
| Forgot the PIN? | Everything but the PIN, after an hour |
| Forgot the lock screen's password? On a desk only | Everything but that password, after an hour |
| Erase everything | Nothing |
| What went wrong | It only shows, for a photo |

If the owner chose to be asked for a PIN, going back and erasing ask for it here too, with two
exceptions. When the running version cannot be opened at all, it goes back without. When the data
partition cannot be opened, the PIN cannot be read either, and erasing is offered without it.

"Forgot the PIN?" switches it off after an hour's countdown on this screen, which anyone can cancel.
The files stay, and the home screen says at the next start that it was done. While there are
children's profiles, it erases everything after that hour instead, so that no child gets rid of the
limits quietly. So the PIN stops programs and passers-by, not someone who has the device to themselves.

The password of a desk's lock screen goes the same way, whether or not there are children's profiles or a PIN. Nothing says so at the next start,
but the lock screen no longer asks.

"Repair the storage" unlocks it if that has not worked yet, and then tries, in this order: the copies of the superblock (`btrfs rescue
super-recover`), an older root (`rescue=usebackuproot`), and dropping the log of the last seconds
(`btrfs rescue zero-log`). It never uses `btrfs check --repair`, which can make things worse.

## How it is made

| File | What it does |
|---|---|
| `repair` | A script that decides what to offer, and does it. Going back and erasing are left to `updater` and `crumpet-os-reset.service` |
| `ask-start-code` | Asks for the [start code of a phone](../docs/ENCRYPTION.md#with-a-start-code-on-a-phone), before its files are open. It is no part of the repair screen, and only uses what draws it |
| `src/` | `crumpet-repair-screen`, which only shows pages and says what was chosen. It draws through the kernel (DRM) and reads keys from it, as no desktop is running |
| `words/` | The texts in each language, by their English text |
| `fonts.py` | Cuts the Noto fonts down to the letters in `words/`, so that they fit in the start file |
| `../mkosi.extra/usr/lib/crumpet-os/starts` | Counts starts that were cut off, and waits for the home screen |

The script writes pages to the program, a line for each thing, and reads one line back:

```
title Erase everything?
text All files, apps, accounts and settings on this device are erased. This cannot be undone.
item cancel<TAB>Cancel
item yes<TAB>Erase everything
show
```

`pin` adds a pad of digits, and `pin shown` one that shows what is typed. `rest 60` turns the screen off when nobody
touched it for a minute. What wakes it does nothing else. With
`rest 5 button` only a button wakes it: during a call the phone is at somebody's cheek. What it knows beside these is in `Page::hear` in `src/page.cpp`. After a tab comes what takes the place
of `%1`.

## Trying a change

```sh
cmake -B build -G Ninja repair && cmake --build build && ctest --test-dir build
build/crumpet-repair-screen --share repair --fonts build/fonts --picture 1920 1080 page.ppm < page.txt
```

`tools/test-updates.sh` with `repair` breaks a virtual machine in each of these ways and repairs it.

## What it cannot do

- With only one version on the device, as before the first update, a broken system partition means
  installing again from a USB stick. The start file has no network and no Wi-Fi firmware to get
  a new system with.
- Only the data partition is repaired. A broken start partition, or a kernel that stops before the
  small system runs, never gets as far as this screen.
- Before the real system runs, only what is plugged in works: USB remotes and controllers, keyboards
  and most touch screens. A TV's own remote (HDMI CEC) needs the graphics card's driver, which comes
  with the real system. Bluetooth remotes work only if the real system got that far. This is
  why the first page always goes on by itself.
- The picture is not turned on phones whose screen is built in sideways.
