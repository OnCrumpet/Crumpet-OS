# Format a stick or memory card

A small window for the desk edition. It is in the menu of apps, and among what Plasma offers when a stick is plugged in.

KDE has Partition Manager for this. It also shows the disk that the system runs from, asks for an administrator's password that
Crumpet OS does not have, and [people told KDE](https://bugs.kde.org/show_bug.cgi?id=377253) that they don't find out how to
format a stick with it. Once KDE's file manager can do it, this can go.

| What will it be used with? | Becomes | Limits |
|---|---|---|
| Everything | exFAT | Old devices often can't read it |
| Older devices | FAT32 (FAT16 on very small ones) | No file over 4 GB. Not offered for 2 TB and more |
| Only Linux | ext4 | Windows and Mac can't read it |

The drive gets one partition, in the old kind of table (MBR) that every device reads, and from 2 TB on in the new kind (GPT).

## What is never offered

- A disk that is built in: udisks calls it part of the system, and lets nobody format it without an administrator.
  A chip that is soldered in and looks like a memory card (eMMC) is left out too, and so is a disk that is wired to USB inside,
  if the computer's firmware says so. Where it does not, such a disk is offered like one on a cable, unless it has a start
  partition, as another system would. The same goes for a chip inside that calls itself removable. If the firmware says
  nothing about that one, it can't be told from an install stick, and is offered.
  The other way round, some drives are missing that could be formatted: an install card in a built-in reader, disks with a
  start partition, as Macs make them, and some in a case with a hub of its own.
- The drive that the system runs from, also when that is a stick or a disk on a cable. Anything on it that is mounted
  outside of `/run/media`, used as swap, or part of a Btrfs over several drives rules out the whole drive.
- The drive with the start menu that this computer started from, if that is another one.
- A drive about which the kernel does not tell all this.

This is looked up when the window shows its list, again when the person says "Erase", and once more after the drive was
closed. A drive goes by the number that the kernel gives each one it meets, so another stick in the same port is another drive.

Before anything is erased the window names every part of the drive, also those without a name. Of two drives that look
the same, one has to be unplugged first.

If a file on it is still open, nothing is erased. What was on a formatted drive is not overwritten, so special programs could
still find parts of it. Don't rely on this before giving a drive away.

## How

- `format-stick` finds the drives and formats one, through udisks. It has no rights of its own.
- `main.cpp`, `Main.qml` and `Format.qml` are the window, `words/` its texts. Claude wrote the translations, and nobody who
  speaks these languages has read them yet.
- `crumpet-format-stick.desktop` is what Plasma shows beside "Open". The names there are the window's title.

`../tests/format.py` and `../tests/tst_format.qml` take a second. Each image build formats a pretend stick in the real thing
(`tools/checks/desk/format.sh`).
