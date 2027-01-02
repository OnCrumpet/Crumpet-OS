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

| When | How others are left alone |
|---|---|
| First start | `prepare-partitions` has our partitions made with types that nobody else uses, and then gives them the real ones. With nothing missing, `systemd-repart` does not run |
| Erasing | Only `crumpet-data` is emptied. No partition is taken away or made |
| Updates and added packages | They go to a partition with one of our names, or nowhere (but see `_empty` below) |
| Every start | Our start files are mounted by the number of the partition that the device started from (`crumpet-os-start-files`). systemd only looks at the first one of the disk, which next to Windows is the one of Windows |
| Every start | `systemd.image_policy` lets systemd open the partition with our start files by itself, and no other |

The last one is about more than tidiness. A Linux that was put to sleep with "hibernate" keeps everything that was open
in its swap. Starting to use that swap throws it away.

## What can still go wrong

- **Another system that updates itself with `systemd-sysupdate`** also calls its spare partition `_empty`. On the
  same disk, ours then refuses to update and says why, as the update could go to either. Added packages still work,
  but can go to the other one if it is large enough.
- **Two copies of Crumpet OS** in one device have the same names, and either can start. If one is an exact copy of the other, an update can
  put its start file on the wrong one. On one disk, erasing one
  can take the files of the other.
- **Going back to the Linux it was installed from** ("back" in [FROM-MARKET.md](FROM-MARKET.md)) takes an `_empty` only if it lies right beside
  the one system partition of ours, or is as large and was made right before or after it. Another one stays, and is then to be deleted by hand.
- **The start menu** also lists another Linux whose start files are on the same disk, and that one may come first.
- **Test images from before this** go by the type again. Don't go back to one, or erase from one, beside another Linux.
- **The other system** may not be as careful with our partitions. What its installer does is not in our hands.
- **Windows with BitLocker** can ask for its recovery key when Secure Boot is switched off, which Crumpet OS needs.
  Have the key at hand first.
- **Windows that was not really shut down** ("fast startup") should not have its files changed from another system.

## Trying it

`tools/test-beside.sh` checks it in seconds, with the real `sfdisk` and `systemd-repart` on a disk in a file, and
`tools/test-installer.sh` does so for installing, also with the power going at five points.
The test `beside` of `tools/test-updates.sh` starts, updates, changes and erases a virtual device that has
another Linux on its disk, and compares every byte of that.
