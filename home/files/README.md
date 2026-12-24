# Crumpet Files

Your own files on the TV, with a remote: see them, open them, copy, move, rename and delete them, on
this device and in the folders that computers and network drives at home share. It is for the TV; the
desk has KDE's Dolphin.

"Crumpet Files" is a working name.

![The first page](../pictures/files.jpg)
![One folder](../pictures/files-folder.jpg)

## What it does

| Press | First page | A folder |
|---|---|---|
| Arrows | Move | Up and down: the files. Right: what can be done with this one. Up from the first: the buttons |
| OK | Open | Open the folder, or the file in the app for it |
| Hold OK, or Menu | More about this one | What can be done with it |
| Back | Leave the app | The folder before, then the first page |

- **Arrived lately** is what came into Downloads, Pictures, Videos, Music or Documents in the last two
  weeks, such as what [a phone sent](../../remote/README.md).
- **Home network** finds computers and network drives that share folders the Windows way (SMB). One that
  does not show itself can be typed as an address. A shared folder that was opened stays on the first page.
- **Films play straight from there**, without being copied first.
- **Sticks** are opened for reading only: files can be copied from one, not to it, and it can be pulled
  out at any time.
- Copying goes on while you look around, and also behind other apps after the Home button.

## A way back

| | On this device | On the home network |
|---|---|---|
| Copying, moving, renaming | "Undo" at the top, until the next thing is done | Only for what was copied to this device |
| Deleting | Goes to "Recently deleted", with "Undo", without a question | It is gone. So it asks first, and says so |
| "Recently deleted" | Put back or delete for good. Nothing leaves it by itself | |

- **Nothing is ever replaced.** Where a name is taken, the new one gets a number.
- **Nothing half done is left.** A copy is made beside its place, under a name nobody sees, and gets its
  own name once it is whole and on the disk. What was cut off, also by a power cut, is cleared away at
  the next start; on another computer, when that shared folder is opened again. Something moved between disks is only taken from the old one after that.
- When the device is too full even for "Recently deleted", it offers to delete for good. What is moved to
  another disk or computer then leaves here for good too, once it is whole there: there is no "Undo"
  for that to another computer.
- 1 GB stays free on the device, so that it can go on working.
- The folders every device has (Downloads, Pictures and so on) cannot be moved, renamed or deleted.

## Passwords

They are asked for on the TV, and either forgotten when the app closes or kept if you say so, once they have opened
something. Kept ones are sealed by systemd (`systemd-creds`) with a key of this device, and of its security chip if it has
one, in `~/.config/crumpet-files.conf`. A copy of that file alone is of no use to anyone. Other programs
of the same user on this device can ask systemd to open it, as with most password stores.

"Take it off this page" on a shared folder forgets its password too, if no other folder of that computer is left.

To open a film from there, `kio-fuse` is given the password too, and shows the folder to every program of
the same user. It is ended with the app or by "Take it off this page", unless a file in it is in use
at that moment: then it lasts until the device is restarted.

## Children

It is not offered in [children's profiles](../../docs/FAMILY.md): files belong to everybody on the device.

## How it is made

| File | What it does |
|---|---|
| `src/disk.cpp` | Everything that touches files of this device. It knows no screen, and `tests/files.cpp` tests it |
| `src/work.cpp` | One thing after the other, with how far it is, stopping and undoing. `tests/work.cpp` tests it; for the part with another computer give it one |
| `src/network.cpp`, `src/opener.cpp` | Shared folders, passwords, opening files in their apps |
| `src/folder.cpp`, `src/places.cpp` | What a folder and the first page show |
| `ui/` | What is on the screen, with the lists, letters and keyboard of the home screen in `../ui` |
| `words/` | The texts in the eleven languages besides English. A test fails when one is missing |

It is written new, as [docs/APPS.md](../../docs/APPS.md) says: the file managers that exist want a mouse
or a finger. It links Qt and KDE Frameworks, both under the LGPL. The bin follows
[freedesktop.org's rules](https://specifications.freedesktop.org/trash/latest), so other programs find
the same files in it. Shared folders are read by KDE's `kio-extras`, a program of its own under the
GPL, and `kio-fuse` shows a file in one to apps that know nothing of networks. Both come with Plasma.

KDE marks a computer that it found by itself with an ending on its name (`.kio-discovery-wsd`). Listing
understands that; making folders, renaming, deleting and `kio-fuse` do not. `Network::reach` finds the
real name first.

## Not there yet

- Tried in a session without a graphics card, with a remote's keys and a Samba server in the same machine:
  no real TV, network drive, Windows PC or Mac.
- No search, no packing or unpacking, no folders of phones by cable, and no other kinds of shares (NFS, WebDAV).
- Files cannot be moved off another computer in one step: copy them, then delete them there. Moving to one
  works, and leaves the file here in "Recently deleted".
- A folder that holds links to other folders, or names with `? * : " < > | \`, cannot be copied to another
  computer as a whole. It says which file stopped it, in KDE's words.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.

The tests of shared folders do not run in the image build, which has no such folder. By hand, with one
that needs no password and is empty:

```sh
FILES_SHARE=smb://127.0.0.1/Testing FILES_SHARE_DISK=/srv/testing build/files/work-test
```
