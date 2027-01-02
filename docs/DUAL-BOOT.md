# Beside another system

Crumpet OS leaves alone what belongs to another system, such as Windows or another Linux, on the same disk or on
another one.

## Installing

The [installer](INSTALLING.md) shows every disk with what is on it. Where there is room, "Next to Windows" comes first.

| The device has | What can be chosen |
|---|---|
| A disk with 33 GB or more that belong to no partition | That room, and nothing else on the disk changes |
| A disk without that room | The whole disk, or the room of partitions that are marked for deleting under "Advanced". For Windows it says how to make room there |
| A second disk | The whole second disk, and the first one stays as it is |

From a stick it does not make a partition of another system smaller: if the power goes while that runs, files can be lost, and each
system has a tool of its own for it. A running Linux with Btrfs is the exception, as Btrfs does this while it is in use and keeps
everything when it is cut off ([how](FROM-MARKET.md#next-to-the-linux-that-is-running)): first `/usr/lib/crumpet-os/running-linux` has the files
move out of the end, then it asks the disk whether they did, and only then the partition ends earlier. Our partition for files comes
right behind it, and the system after that. Choose which system starts in the device's start menu. Windows may put
itself first again after an update.

While it writes, our partitions have types that nobody uses, so that no system takes them for its own. Both get their
real ones in one write, once all of it was compared, and only then the firmware hears of it. If the power goes before, the disk is as it was for everyone else, and the next
try takes away what was left.

The sticks for [many boxes](BATCH.md) take the whole disk of a device that has only one.

## What is ours

`systemd-repart`, `systemd-sysupdate` and the part of systemd that opens partitions by itself go by the *type* of a
partition. Every Linux uses the same types. So we tell ours by name:

| Name | What |
|---|---|
| `crumpet-os_VERSION` | A system partition |
| `_empty` | The second system partition with nothing in it. It has to be at least as large as the running one |
| `crumpet-data`, `crumpet-new` | Files, apps and settings ([ENCRYPTION.md](ENCRYPTION.md)) |
| `crumpet-moving`, `crumpet-moved` | The room of the system from before, while our files go there ([below](#the-system-it-was-installed-from)) |

| When | How others are left alone |
|---|---|
| First start | `prepare-partitions` has our partitions made with types that nobody else uses, and then gives them the real ones. With nothing missing, `systemd-repart` does not run |
| Erasing | Only `crumpet-data` is emptied. No partition is taken away or made |
| Updates and added packages | They go to a partition with one of our names, or nowhere (but see `_empty` below) |
| Every start | Our start files are mounted by the number of the partition that the device started from (`crumpet-os-start-files`). systemd only looks at the first one of the disk, which next to Windows is the one of Windows |
| Every start | `systemd.image_policy` lets systemd open the partition with our start files by itself, and no other |

The last one is about more than tidiness. A Linux that was put to sleep with "hibernate" keeps everything that was open
in its swap. Starting to use that swap throws it away.

## The system it was installed from

Whoever [installed from a running Linux](FROM-MARKET.md#next-to-the-linux-that-is-running) finds it under "Updates and system" in the TV's
settings, for as long as it is there:

1. **Bring over its files.** They are copied into a folder "From ..." of the person's own. Its partitions are only opened to be read, and what it
   was locked with is asked for once and kept nowhere. Hidden files stay behind: most are settings of programs that are not here, and a
   folder full of them helps nobody. The question before removing says that everything else goes.
2. **Remove it and use its room.** This asks first, also for the PIN if there is one. Its partitions go in one write, and ours for files comes
   to where they began. Partitions that Windows also starts from stay.

```
before     [ old system            ][ files ][ start files ][ system ][ spare ]
removed    [ crumpet-moving        ][ files ][ ...
moved      [ crumpet-moved         ][ empty ][ ...
restarted  [ files                          ][ ...
```

Btrfs moves the files while they are in use: the new room is added to it, and then the old one taken out of it. Until that is over some are
here and some there, so a start opens both. Whatever it is cut off at, the next start goes on with it. With a passphrase the files begin to
move after the next start, as only then somebody types it. The new place has the same key as the old one, and the old copy of it is
destroyed.

What is removed is only what the installer wrote down as used by that Linux, and looked at again at that moment:
- Its start partition stays if anything else can start from there: Windows, another Linux, or a folder that is not known.
- If there is another Linux on the disk, only the partition with the system itself goes. The two may share the others, such as `/home` or a swap.
- An SSD is told to forget it all. A disk that cannot do that is overwritten with zeros first, which takes hours on a large hard disk, and a
  percentage says how far that is. Of an encrypted one only the first 16 MB with its keys are overwritten: nobody can read the rest without them.

While the files move, a phone refuses a new start code, and the passphrase should not be changed either. Test images from before this do not open them: don't go
back to one until they have arrived.

The desk has no page for this yet. In a terminal it is `crumpet-os-old-system`.

## What can still go wrong

- **Another system that updates itself with `systemd-sysupdate`** also calls its spare partition `_empty`. On the
  same disk, ours then refuses to update and says why, as the update could go to either. Added packages still work,
  but can go to the other one if it is large enough.
- **Two copies of Crumpet OS** in one device have the same names, and either can start. If one is an exact copy of the other, an update can
  put its start file on the wrong one. On one disk, erasing one
  can take the files of the other.
- **Going back to the Linux it was installed from** ("back" in [FROM-MARKET.md](FROM-MARKET.md)) takes an `_empty` only if it lies right beside
  the one system partition of ours, or is as large and was made right before or after it. Another one stays, and is then to be deleted by hand.
- **Two Linuxes in one Btrfs**, each as a subvolume, look like one. Removing the one that Crumpet OS was installed from removes both.
- **The start menu** also lists another Linux whose start files are on the same disk, and that one may come first.
- **Test images from before this** go by the type again. Don't go back to one, or erase from one, beside another Linux.
- **The other system** may not be as careful with our partitions. What its installer does is not in our hands.
- **Windows with BitLocker** can ask for its recovery key when Secure Boot is switched off, which Crumpet OS needs.
  Have the key at hand first.
- **Windows that was not really shut down** ("fast startup") should not have its files changed from another system.

## Trying it

`tools/test-beside.sh` checks it in seconds, with the real `sfdisk` and `systemd-repart` on a disk in a file, and
`tools/test-installer.sh` does so for installing, also with the power going at several points. `tools/test-old-system.sh` takes the files and the
room of a system from before, on a disk in a file, with the power going at 16 points.
The test `beside` of `tools/test-updates.sh` starts, updates, changes and erases a virtual device that has
another Linux on its disk, and compares every byte of that.
