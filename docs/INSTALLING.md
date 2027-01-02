# The installer

The `install-` file of a release is a USB stick that installs Crumpet OS, or starts it without changing the device.
How to write it to a stick is in the [README](../README.md#installing). Programs that do that for a person, such as
Crumpet Market, and installing from a running Linux without a stick are in [FROM-MARKET.md](FROM-MARKET.md).

## What a person sees

| Page | What it asks |
|---|---|
| Language | Only that. The first setup takes it over, with whether the screen is read aloud |
| Welcome | Install, try it first, or turn off |
| Where | Every disk by its maker's name, size and what is on it. What loses nothing comes first |
| Check | The disk now and afterwards, side by side. **Nothing has changed up to here** |
| Installing | Nothing. Writing, checking and making it start, with the time that is left |
| Done | Restart, or turn off |

Everything works with arrows, OK and Back: a remote, a controller, a keyboard, a mouse or a finger.

## Advanced

One line at the end of "Where" opens what most people never need. Whatever is changed there is said under that line. The
last page before installing says it again, with the partitions that go by name.

| Choice | What it does | As it is without it |
|---|---|---|
| Delete partitions | Marks them, and shows the room that makes. They go when the installing starts, not before | None |
| Disks plugged in from outside | Shows them too, for Crumpet OS on a USB disk | Not shown |
| Space for your files | The most that files, apps and settings get. The rest belongs to no partition, also after erasing the device | All of the room |
| A passphrase at every start | Files cannot be read without it ([how](ENCRYPTION.md)) | The device starts without asking |
| Start Crumpet OS by itself | Off: the device goes on starting what it started before | On. For a disk from outside, off |
| Show the start menu | For 5 seconds at every start | Holding the space bar shows it |
| Options for the kernel | Added to ours, in a file of their own that updates do not touch: `loader/addons/crumpet-options.addon.efi` | None |
| Open a terminal | As root, with `cfdisk`, `lsblk` and everything else in the system. Afterwards the disks are looked at anew | |

**What other installers have and this one does not:** choosing a place for each folder, other file systems, LVM, a system
on a RAID, and installing anew while keeping the files of before. Crumpet OS updates as a whole, goes back as a whole and erases in seconds, and its partitions are what
makes that work. Other partitions can be made in the terminal, and stay as they are. Making a partition of another system smaller is left to that
system, or to the terminal. Only when Crumpet OS is installed [from a running Linux](FROM-MARKET.md#next-to-the-linux-that-is-running), it does that.

## Why it is like that

| Others | Here |
|---|---|
| Ubuntu, Linux Mint and Fedora let people try before installing, from the same stick | The same, as a choice on the second page and not on a menu before it |
| elementary installs first and asks for the account after the restart | The same. Name, network and the rest belong to the first setup, which every device has anyway |
| Ubuntu and Mint shrink Windows | We say how to do it in Windows, which knows its own files best |
| Most have one button for erasing, and it is ready to be pressed | With something to lose, "Choose something else" is the one that is ready. Pressing OK again and again erases nothing |
| Partitions can be made by hand, on a page that everyone passes | Under "Advanced", for deleting and for how much room to take. The partitions of the system itself are always the same |

## How it works

| Part | What |
|---|---|
| `tools/install-stick.sh` | Makes the stick out of an image. Its kernel options start `crumpet-installer.target` |
| `home/install/` | The pages, with the parts of the first setup (`home/setup/`). They run as `crumpet`, who can write to no disk |
| `/usr/lib/crumpet-os/installer` | What looks at the disks and writes, as root. It takes one question as JSON on `/run/crumpet-os-installer` |
| `/usr/lib/crumpet-os/installing` | What it shares with `put-on`, the installer in plain text for [many boxes](BATCH.md) |
| `/usr/lib/crumpet-os/from-installer` | Takes the language over when the device starts for the first time |

The disk is looked at once more right before it is written to. If anything about it is not as it was shown, nothing
happens and the person chooses again. Afterwards all of the system is read back from the disk and compared.

If the pages cannot be shown, the plain text comes up instead. It names the disk and waits for Enter.

## Trying it

```sh
tools/test-installer.sh                          # seconds, as root, on loop devices
tools/test-sticks.sh IMAGE screens beside        # in a virtual machine
```

Disks of a RAID are not offered. One disk left over from a RAID can show as in use: `mdadm --stop` in the terminal lets go of it. Not tried: a real device.
