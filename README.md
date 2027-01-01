# Crumpet OS

An open-source operating system for the TV, the phone and the desk, with
[Crumpet Market](https://github.com/OnCrumpet/Crumpet-Market) and
[Crumpet Browser](https://github.com/OnCrumpet/Crumpet-Browser) already on it. It is based on
Arch Linux. The system is one read-only image that is replaced whole when it updates, and
goes back to the one before if the new one does not start.

> **Nothing to install yet.** This is the start of the work. No release has been published, and
> images have only been run in virtual machines. Do not put it on a device you need.

## Three editions, one base

| Edition | Starts into |
|---|---|
| `tv` | [Crumpet's own home screen](home/README.md), or Plasma Bigscreen for who prefers it. Both can be steered from [a phone](remote/README.md), and phones and computers can [cast](cast/README.md) to them |
| `phone` | Plasma Mobile, or [Crumpet's own interface](phone/README.md), an early version to try (virtual machines only, also on ARM) |
| `desk` | Plasma Desktop |

Everything under `mkosi.conf`, `mkosi.extra` and `mkosi.postinst.chroot` is shared. An edition
is a short list of packages and the session it starts, in `mkosi.profiles`. Which apps come with
each is in [docs/APPS.md](docs/APPS.md). [Move in](movein/README.md) brings someone's things from their old
device to any of them. What only a PC or only an ARM device needs is in
`mkosi.conf.d`.

## Building

On an Arch Linux system with `mkosi` (27 or newer), as root, with about 30 GB free:

```sh
./build.sh tv 1          # edition, version
./build.sh tv 1 test     # the same with what a virtual machine needs
```

`fetch-apps.sh` gets the released Crumpet apps the first time and checks their sums. The
Arch packages come from one day's archive, set by `Snapshot` in `mkosi.conf`. That archive
sometimes drops a download: run the build again and it carries on.

On an ARM machine the same command makes an ARM image, from the packages of
[Arch Linux ARM](https://archlinuxarm.org), a project of its own. It keeps no earlier days, so an ARM
image always has that day's newest packages. This is for virtual machines: a real phone needs a
kernel, firmware and start files made for it.

**Never publish an image built with `test`.** It has a known root password, a user without
one, and takes updates signed with a throwaway key from a local address.

To try one:

```sh
tools/vm.py start out/crumpet-os-tv_1-test.raw
tools/vm.py shot screen.png
```

## Automatic builds

Every pull request builds the editions it can touch on GitHub, starts each in a virtual machine
and checks it (`.github/workflows/images.yml`). A draft builds nothing until it is marked ready.

Pull requests are meant to go into `main` through GitHub's merge queue, which builds and checks
all three editions out of `main`, the pull request and all that is ahead of it in line. So a
change made for one edition cannot break another, nor two changes each other, without anyone
noticing. [docs/MERGE-QUEUE.md](docs/MERGE-QUEUE.md) says how it is set up, and
[CLAUDE.md](CLAUDE.md) how to work here.

The image checked is the ordinary one, not a `test` one. `tools/check.py` hands the checks in
from outside as [systemd credentials](https://systemd.io/CREDENTIALS), so nothing in the image
is different. They look at whether the right shell starts, the system is read-only, `/var` is on
its own partition, no service failed, and Market and Browser each open a window and stay open. On
the TV and the phone they also change over to Crumpet's own home screen and back.

The phone edition is also built and checked for ARM. GitHub's ARM machines cannot run a virtual
machine at full speed, so there everything is emulated and takes much longer.

Each run keeps pictures of the screens, the package list and the logs for 14 days. It does not
keep the images, and nothing is published.

| Do this | Like this |
|---|---|
| Move to newer packages | Change `Snapshot` in `mkosi.conf` in a pull request, and see if it passes |
| Try a day without changing anything | Run the workflow by hand and give it the day |
| Try updates on a branch | Run the workflow "Updates" by hand and name the tests. It also runs each night on `main` |
| Check that an image can be built without Arch's servers | Run it by hand with "from our own copy" ticked |

`tools/package-copy.py` makes that copy. Each release keeps one, because Arch's archive drops
downloads.

The phone also gets a pretend modem, to call, be called and text ([docs/CALLS.md](docs/CALLS.md)).

What this cannot see: real hardware, sound, video playback and a remote. Updates are tried
before a release.

## Making a release

Start the workflow "Release" by hand on `main` (`.github/workflows/release.yml`). It

1. stops at once if the signing key is not set up ([docs/UPDATES.md](docs/UPDATES.md)), or if
   the version would not come after every earlier one
2. builds and checks all three editions as above, and tries updating, going back and losing
   power on the TV edition (`tools/test-updates.sh`)
3. signs the list of files, and checks the signature against `keys/` as a device does
4. leaves everything in a draft release, which only the maintainers can see. If anything went
   wrong, the draft is deleted.

Publishing the draft is a person's decision, and sends it to devices. No release has been
published yet: licence and codec questions about the packages come first. The copy of the
packages is in the draft too, and the same questions apply to it.

Each edition has four files in a release, and a copy of its packages. `crumpet-os.json` says what there is, for
[programs that install it](docs/FROM-MARKET.md):

| File | For |
|---|---|
| `install-crumpet-os-EDITION_VERSION.raw.xz` | People: a USB stick to install Crumpet OS from, or only try it |
| `disk-crumpet-os-EDITION_VERSION.raw.xz` | Virtual machines, and making [sticks for many boxes](docs/BATCH.md) |
| `crumpet-os-EDITION_VERSION.root.raw.zst` and `.efi` | Devices, which get them as an update |
| `packages-EDITION_VERSION.tar.00`, `.01` and so on | Us. `cat packages-EDITION_VERSION.tar.* \| tar -x` puts them together |

GitHub takes no file of 2 GiB or more, and an edition with many apps comes near that. Every run
says how large the update is, and fails when it is too large for a release.

## Installing

Once there is a release:

1. Get the `install-` file of the edition you want, and write it to a USB stick of 16 GB or more with
   [balenaEtcher](https://etcher.balena.io). This erases the stick.
2. Put the stick in the device, turn off Secure Boot in its firmware settings, as the start files are not
   signed for it, and start from the stick.
3. Choose your language, and then whether to install or only try it. Nothing on the device changes before
   the last page, which shows what would go and what stays.

It goes on a whole disk, or into free space next to Windows or another Linux: see
[docs/INSTALLING.md](docs/INSTALLING.md). Partitions, a passphrase, options for the kernel and a terminal are there under "Advanced".

The first start takes the rest of the disk for a second system and people's files.

## How a device is laid out

| Partition | Holds |
|---|---|
| Start files | One per installed version, with the count of tries left in its name |
| System A and B | The read-only system. An update is written to the one not running |
| Data | `/var`, [encrypted](docs/ENCRYPTION.md), with people's files, the apps they add and [what they set for the device](docs/SETTINGS.md) |

Updates are signed, tried out before they are kept, and undone if they do not work.
People can also add Arch packages to the tested system, or move all of it to Arch's newest, and that
is undone the same way: see [docs/UPDATES.md](docs/UPDATES.md).

## Known gaps

- The [installer](docs/INSTALLING.md) makes no room by itself on a disk that is full, and was tried in
  virtual machines only.
- A version that was kept and later stops starting brings the [repair screen](repair/README.md), which
  can go back. With only one version on the device, a broken system has to be installed again.
- A kernel that hangs before the first system service starts is not noticed by the watchdog.
  Pulling the plug counts as a try, so doing that twice goes back.
- `/etc` is read-only. Language, time zone, keyboard, name and networks are kept elsewhere
  ([docs/SETTINGS.md](docs/SETTINGS.md)), and nothing else that lives there can be changed.
- The account has no password. On a desk the [lock screen has one of its own](desk/README.md), and on a phone a PIN,
  for whoever wants it. Plasma's page "Users" offers to change the account's, which does not work.
- The machine ID comes from the firmware. Some boards share one or have none.
- ARM images are not part of a release, and on ARM people cannot add packages of their own.
- Nothing has been tried on a real device yet:
  see [docs/FIRMWARE.md](docs/FIRMWARE.md).

## Licence

What is written for Crumpet OS is under the [Apache License 2.0](LICENSE): anyone may use it, change it
and sell devices with it ([what that takes](docs/DEVICE-MAKERS.md)). A few parts are under other licences, and an
image holds many programs, each under its own, Crumpet Market and Crumpet Browser under the GPL:
[docs/LICENCES.md](docs/LICENCES.md). The name Crumpet and its logos are not covered:
see [TRADEMARKS.md](https://github.com/OnCrumpet/.github/blob/main/TRADEMARKS.md).

Crumpet OS is not affiliated with or endorsed by Arch Linux or KDE.
