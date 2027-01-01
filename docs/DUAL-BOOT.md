# Beside another system

Crumpet OS leaves alone what belongs to another system, such as Windows or another Linux, on the same disk or on
another one. Installing is different: the [install stick](BATCH.md) takes a whole disk.

## Installing

| The device has | What the install stick does |
|---|---|
| One disk | Erases all of it. It says so first if it finds Windows, Linux or Crumpet OS there, and waits for Enter. A stick made with `--batch` does not ask |
| Two or more | Stops and erases nothing, as it cannot know which one is meant |

So two systems in one device take two disks for now: unplug the one to keep, install, and plug it back in. Then choose
which system starts in the device's firmware menu. Windows may put itself first again after an update.

Installing into free space on a disk that is in use is not offered.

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
| Erasing | Only `crumpet-data` is taken away |
| Updates and added packages | They go to a partition with one of our names, or nowhere (but see `_empty` below) |
| Every start | `systemd.image_policy` lets systemd open the partition with our start files by itself, and no other |

The last one is about more than tidiness. A Linux that was put to sleep with "hibernate" keeps everything that was open
in its swap. Starting to use that swap throws it away.

## What can still go wrong

- **Another system that updates itself with `systemd-sysupdate`** also calls its spare partition `_empty`. On the
  same disk, ours then refuses to update and says why, as the update could go to either. Added packages still work,
  but can go to the other one if it is large enough.
- **Two copies of Crumpet OS** in one device have the same names, and either can start. On one disk, erasing one
  can take the files of the other.
- **The start menu** also lists another Linux whose start files are on the same disk, and that one may come first.
- **Test images from before this** go by the type again. Don't go back to one, or erase from one, beside another Linux.
- **The other system** may not be as careful with our partitions. What its installer does is not in our hands.
- **Windows with BitLocker** can ask for its recovery key when Secure Boot is switched off, which Crumpet OS needs.
  Have the key at hand first.
- **Windows that was not really shut down** ("fast startup") should not have its files changed from another system.

## Trying it

`tools/test-beside.sh` checks it in seconds, with the real `sfdisk` and `systemd-repart` on a disk in a file.
The test `beside` of `tools/test-updates.sh` starts, updates, changes and erases a virtual device that has
another Linux on its disk, and compares every byte of that.
