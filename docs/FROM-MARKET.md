# Installing from Crumpet Market, Fetch or another program

For whoever makes a program that offers Crumpet OS to a person. Nothing here is needed to install it by hand.

| The person has | The way | What the program does |
|---|---|---|
| Windows, macOS, or any other computer | A USB stick | Gets the `install-` file, checks it, writes it, adds [the choices](#choices-made-ahead) |
| A Linux that is running | The same, or [without a stick](#without-a-stick) | Asks the installer that is inside the file |

Both ways end in the same program, `/usr/lib/crumpet-os/installer`. It finds the disks, says what is possible, looks
once more right before it writes, and compares everything afterwards. **A program should show what that says, and not
decide by itself which disk is safe.**

## What a release holds

Releases are [GitHub's](https://github.com/OnCrumpet/Crumpet-OS/releases), with the files attached. The newest one's are at
`https://github.com/OnCrumpet/Crumpet-OS/releases/latest/download/` and the name of the file. GitHub takes no file of 2 GiB or
more, and every build checks that.

Every release has `crumpet-os.json`. It is in the signed list `SHA256SUMS`, so check in this order:

1. `SHA256SUMS.gpg` is a signature of `SHA256SUMS` by the key in [`keys/crumpet-os.pgp`](../keys). Keep a copy of the key
   in the program. One that comes from the same place as the files proves nothing.
2. The sum of `crumpet-os.json` is the one in `SHA256SUMS`.
3. The sum of the `install-` file is the one in either of them, before it is written anywhere.

```json
{"format": 1, "version": "2027.02.01", "plan": 1, "beside_running": true,
 "files": [{"file": "install-crumpet-os-tv_2027.02.01.raw.xz", "for": "install", "edition": "tv",
            "processor": "x86-64", "bytes": 1900000000, "unpacked": 9000000000, "sha256": "...", "unpacked_sha256": "..."}],
 "needs": {"uefi": true, "secure_boot": false, "memory_bytes": 4000000000, "stick_bytes": 16000000000,
           "disk_bytes": 21474836480, "free_bytes_beside": 34359738368}}
```

| Key | What |
|---|---|
| `for` | `install`: for people. `disk`: for virtual machines and [many boxes](BATCH.md), and never to be offered as an installer |
| `edition` | `tv`, `phone` or `desk` |
| `processor` | `x86-64` or `arm64` |
| `unpacked` | How large it is without `.xz`, which is what goes on the stick |
| `plan` | The highest `format` of [the choices](#choices-made-ahead) that this release knows |
| `beside_running` | `true`: its installer can go [next to the Linux that is running](#next-to-the-linux-that-is-running) and make the room for that. Without this key it can't |
| `free_bytes_beside` | What has to belong to no partition, in one piece, to go next to another system |

A `format` that the program does not know means: send the person to the release page. Unknown keys mean nothing.

## Before it starts

| Look for | Why |
|---|---|
| UEFI | It does not start any other way |
| Secure Boot | It has to be off. Say so before the stick is written, with how to do it |
| BitLocker or device encryption | Windows can ask for its recovery key once Secure Boot is off. Have the person get it **first** |
| Room | Next to Windows it needs `free_bytes_beside`. Windows makes it: Disk Management, Shrink Volume |
| A backup | Ask for it, also when nothing is to be erased |
| The stick | Everything on it goes. Name it by maker and size, and offer nothing that is built in |

## Choices made ahead

Once the stick is written, its first partition (FAT) can get a file `crumpet-plan.json`. The pages then begin with
what was chosen. **It never presses a button**: the person at the device still sees the disk, before and after, and
starts it there.

```json
{"format": 1, "language": "de", "how": "beside", "disk": {"serial": "S5GXNX0T", "name": "Samsung SSD 980", "size": 1000204886016},
 "files": 200}
```

| Key | What | Without it |
|---|---|---|
| `language` | One of `ar de en es fr hi it ja ko pt ru zh` | The person chooses |
| `how` | `beside` (next to what is there) or `whole` (erases the disk) | The person chooses |
| `disk` | `serial`, or `name` and `size` in bytes. It has to fit exactly one disk, or nothing is chosen | The person chooses |
| `outside`, `remove`, `files`, `first`, `menu`, `options` | As [below](#what-can-be-asked) | What suits most devices |

A passphrase does not belong there, and is ignored: anyone who finds the stick could read it. The file stays on the
stick and is not copied to the device.

## Without a stick

From a Linux that is running, [`tools/install-from-linux.sh`](../tools/install-from-linux.sh) opens the `install-` file and
runs the installer that is in it:

```sh
xz -dk install-crumpet-os-tv_VERSION.raw.xz
sudo tools/install-from-linux.sh install-crumpet-os-tv_VERSION.raw                  # what is possible
your-program | sudo tools/install-from-linux.sh install-crumpet-os-tv_VERSION.raw - # a request, as one line
```

A program does the same, or brings that script along. It needs root, so ask through the desktop (polkit), for
this one thing. Show the person the disk as it is now and as it will be, as the installer's page does, before "put".

- **What is in that file runs as root.** So check and unpack it where only root can write, and compare with
  `unpacked_sha256` there. A file in the person's folder could be changed by any program of theirs after it was checked.
- The request comes in on the standard input and never as an argument, which everyone on that system could read: it
  can hold a passphrase. Don't keep it in a file either.
- The disk that this Linux runs from can only be used next to it, and the installer can [make that room](#next-to-the-linux-that-is-running).
- Another disk can be used as a whole, if the kernel has no part of it in use: nothing mounted, no swap, LVM, RAID or ZFS.
- It is the same for every Linux with erofs, loop devices and util-linux. A program inside a Flatpak cannot do it itself.
- **The unpacked file needs room too**, `unpacked` bytes, until it is done. If it lies on the system that gets smaller, what
  "look" says counts it already.
- **After "put" the file can go**, if Crumpet OS lies on the disk that this Linux runs from. For "next", "back" and "look" that disk does, such as
  `/dev/nvme0n1`: `install-from-linux.sh /dev/nvme0n1 -` uses the installer that is in the Crumpet OS on it. "put" answers `stick` there.
  "back" first copies that to `/var/lib/crumpet-install`, which needs up to 6 GB, and says `{"at": "copying"}`: seconds, or minutes on
  a slow disk. The copy stays until all of the room is given back. So go one way: who asked "back" with the file and got the note `again` needs the file
  for the second time too.
- There is no such way on Windows or macOS. Neither can write next to itself safely, so it is the stick there.

## Next to the Linux that is running

The person needs no stick and no free partition. The other system keeps its files and starts as before until Crumpet OS
has shown that it works:

```
look  →  put (shrink, first: "once")  →  restart  →  Crumpet OS, one time
                                                       ├─ first setup finished: it is first from then on
                                                       └─ anything else: the next start is the old system again
```

1. "look" says under `running` what this Linux is, and whether it can be made smaller. Only Btrfs can do that while it is in use,
   and it is what Fedora's desktops have by default. ext4, XFS, LVM and files on several disks cannot, and the stick remains for those.
2. Let the person choose between `least` and `most`. More is better: this is all the room there is for their files at first.
   Say that they need a backup all the same.
3. If `encrypted` is true, their files were safe if the device was stolen. Offer a `passphrase`, and say that it is asked for at every
   start, on a keyboard.
4. Ask once more, and then "put" with `"how": "beside"`, `"shrink"` and `"first": "once"`. **Once it has begun it goes on to the end**, also if the
   program that asked is closed, and it cannot be cancelled. Everything before it only looks.
5. Say what comes: "At the next start Crumpet OS comes up. If something does not work there, turn the device off and on, and your
   old system is back." Then restart it the way the desktop does.

Who comes back to the old system can try again with "next", or have all of the room back with "back".

**Secure Boot has to be off** (`secure_boot` in the answer to "look"). With it on, the firmware refuses Crumpet OS and goes on
to the old system.

## What can be asked

One line of JSON goes in, and lines of JSON come out.

**`{"do": "look"}`** answers `{"version", "plan", "secure_boot", "now", "disks": [...]}`. Of each disk:

| Key | What |
|---|---|
| `id`, `seen` | Give both back with "put". If anything on the disk is different by then, nothing is done |
| `name`, `serial`, `size` | To show, and to find it again |
| `has`, `parts` | What is on it: `Windows`, `Linux`, `Crumpet OS`, and every partition with `uuid`, `size`, `label`, `files` |
| `other` | There is something on it, and nobody knows what |
| `why` | Empty, or why it cannot be used: `outside` (plugged in from outside), `locked` (only to be read), `small`, `used`, `raid`, `elsewhere` (Crumpet OS is on another disk). With `used` it can still go next to what is there |
| `beside` | Empty, or why it cannot go next to what is there: `room`, `ours`, `old`, `raid`, `unclear` |
| `free` | The largest room that belongs to no partition |
| `running` | Empty if the Linux that asks does not run from this disk. Otherwise `name`, `parts` (the UUIDs of the partitions it uses for itself. Another system can use them too, such as Windows the start partition, so this does not say what may be deleted), `system` (the UUID of the one with the system itself, or nothing if that is on another disk), `start` (the folder of its start files, such as `fedora`, or nothing if that is not certain), `shrink` and `back` |

An installer from before this has no `running`, and takes none of what belongs to it.

| Key of `shrink` | What |
|---|---|
| `why` | Empty, or why it cannot be made smaller: `kind` (not Btrfs, only to be read, or something other than LUKS lies between), `several` (on several disks), `room` (too full) |
| `least`, `most` | By how many bytes it has to get smaller, and can at the most. 10 GB or more stay free there |
| `uuid`, `size`, `files` | Its largest partition, which is the one that gets smaller |
| `encrypted` | Its files are on an encrypted partition |

`back` is how many bytes that partition would get back with "back", or 0.

`now` is for a program that was closed meanwhile: what the last "put", "next" or "back" since this system started is doing, or how it
ended. `null` if there was none. Otherwise it has `do`, `disk`, `going`, and the last answer: `at` and `percent`, or `done` and `notes`, or `failed` and
`detail`. If `going` is `false` and there is neither `done` nor `failed`, it was ended by force. While `going` is `true`, no disk has
`running`, `disks` can be empty, and "put" answers `twice`. `disks` is also empty once Crumpet OS is gone from a disk that is asked itself. Ask "look" again every few seconds.

**`{"do": "put", "disk": ID, "seen": SEEN, "how": "beside"}`** writes. It answers `{"at", "percent"}` again and again, and at
last `{"done": true, "notes": [...]}` or `{"failed": WHY, "detail"}`. Until it is done, the device starts as before.

| Key | What |
|---|---|
| `how` | `beside` or `whole` |
| `language`, `aloud` | The first setup takes them over |
| `outside` | `true`: disks that are plugged in from outside, too. Also for "look" |
| `remove` | UUIDs of partitions to delete. Also for "look", which then says what room there would be |
| `files` | The most that people's files get, in GB. The rest of the room stays free, also of what `shrink` made |
| `passphrase` | Asked for at every start: [ENCRYPTION.md](ENCRYPTION.md). Letters, digits and signs of an English keyboard |
| `first` | `false`: the device goes on starting what it starts now. The same without it if `outside` is `true`. `"once"`: it comes at the next start, and is first only after its first setup was finished |
| `shrink` | Only with `beside`: so many bytes smaller is the Linux that is running made first |
| `menu` | For how many seconds the start menu shows |
| `options` | More options for the kernel, also after updates |

**`{"do": "next", "disk": ID, "seen": SEEN}`** has the Crumpet OS on that disk come at the next start, once more and only then.

**`{"do": "back", "disk": ID, "seen": SEEN}`** takes away the Crumpet OS that lies behind the Linux that is running, **with all files in it**,
and gives that Linux the room. Ask the person first. It takes nothing away if something uses it, or another system starts from the same start partition by now: that is failed `write`.

| Answer | Means |
|---|---|
| note `order` | The firmware did not take the new start entry, or not in the right place, and then it has none. The device starts as before. Say how to choose it in the device's start menu |
| note `chosen` | The person wanted to choose it there |
| note `again` | After "back" from an encrypted system: ask "back" once more after a restart, and the files get the rest of the room |
| failed `shrink` | The old system could not be looked at, or not be made smaller. Nothing of it is lost, and it may be smaller already |
| failed `order` | The firmware does not know that Crumpet OS. Say how to choose it in the device's start menu |
| failed `changed` | The disk is not as it was shown. Look again, and let the person choose again |
| failed `twice` | It is running already |
| failed `stick` | The file or stick cannot be read |
| failed `room` | "back" has no room for its copy |
| failed `write`, `bad` | The disk did not take it, or gives back something else |
| failed `what` | The request is wrong |

There may be more of each later. Say "it did not work" for those that the program does not know, with `detail`.

## Trying it

`tools/test-installer.sh` asks all of this of disks in files. `tools/install-stick.sh` makes an `install-` file out of an
image, and [INSTALLING.md](INSTALLING.md) says what people see.
