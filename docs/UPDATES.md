# Updates, going back and starting over

An update is a whole new system. It is written beside the running one and takes over at the
next start. If it does not work, the device goes back by itself.

## What happens

1. `crumpet-os-update check` gets `SHA256SUMS` and its signature from the latest release. A list
   that is not signed with the Crumpet OS key is refused, and so is a file that does not match it.
2. `crumpet-os-update install` writes the system partition that is not running, and after it the
   start file. Until the start file is there the new version cannot be started, so an update that
   is cut off changes nothing. A power cut at the very end can leave that file empty; it is then
   removed, and the update offered again.
3. The next start is the new version's trial. It has two tries, counted by systemd-boot in the
   start file's name. `check-health` marks the version good once the home screen has been up for
   20 seconds, with network, data partition and updater working.
4. A trial that goes wrong restarts by itself. After two, systemd-boot starts the version before.

| When a new version | it is restarted by |
|---|---|
| makes the kernel panic, or has a broken system partition | `panic=10`, or `give-up` in the initrd |
| starts but is not healthy within 4 minutes | `crumpet-os-healthy.service` |
| gets stuck, with nothing failing | `crumpet-os-deadline.timer`, after 6 minutes |
| stops answering | the watchdog, after 30 seconds, also long after the trial |

A version that was kept and fails later does not restart for ever: the
[repair screen](../repair/README.md) comes, with going back as one of its choices.

An update is refused during a trial, as it would replace the only version known to work.

## By itself

`crumpet-os-quiet.timer` runs `quiet` every hour that the device is on. Once a day that asks the
server, and a newer tested version is installed for the next start. Nothing restarts and nobody is
asked. It waits

- on a metered network, or one that NetworkManager takes for one, such as a phone's hotspot
- on battery
- while sound is playing, but for three days at most, as some devices play whenever they are on. It
  asks the sound card, so Bluetooth headphones are not noticed
- while another version is on trial or waits for a restart
- a week, when the version does not go together with added packages
- a day, when the same version could not be installed

A system on Arch's newest packages (`newest`) is only told that there is a version. Installing it
would also move everything else to what Arch has that day.

`crumpet-os-update automatic look` only asks the server, and `off` does not do that either. The choice is
in `/var/lib/crumpet-os/settings/automatic`, so updates keep it and erasing everything does not.

## What people are told

`news` in `status` is `null`, or the one thing worth telling the person: `kind`, `version`, and a
`title` and `text` in plain English. Crumpet's home screens say the same in the language of the device
(`home/src/news.cpp`), so change both: `home/tests/news.cpp` fails if they differ.

| `kind` | When |
|---|---|
| `pin_off` | Someone switched the PIN off on the repair screen. It comes before the rest |
| `failed` | A version did not work, and the device went back by itself |
| `went_back` | A person went back, and the restart is done |
| `held_back` | A tested version does not go together with what was added, so there are no fixes |

Crumpet's TV home screen shows it above the apps, and the phone's under the date. Plasma shows a notification, except
on the TV: Bigscreen takes notifications and shows none, so there it is a window with a button, and only
after a start, as it would cover what somebody watches. After
`crumpet-os-update seen ID` it is not said again to that person, on any screen. Whoever shows it can use
other words for the same `kind`, for another language. `/run/crumpet-os/changed` is written to
whenever `status` may have changed.

## A full disk

An update does not need space on the data partition. The home screen does: with none left it
does not start, and nobody could delete anything. So `keep-room` sets 1 GB aside in four pieces
and gives one up when less than 100 MB is free, at most once per start. The pieces are set aside
again when there is space. When all four are used up and the disk is full again, the home screen
does not start, and the [repair screen](../repair/README.md) comes.

What the updater notes for itself, such as when it last asked, is then kept in memory until there is
space (`keep`), so updates still come by themselves.

## Commands

Whoever is at the device can run these. Some [ask for a PIN](#asking-for-a-pin) if the person chose
that. The work is done by system services, so closing the app that asked does not stop it.

| Command | Does |
|---|---|
| `crumpet-os-update status` | Prints what is installed, as JSON |
| `crumpet-os-update check` | The same, with `available` |
| `crumpet-os-update install` | Installs it for the next start, printing how far it is |
| `crumpet-os-update install without PACKAGE...`, `install tested` | Installs it [without changes that do not fit](#when-the-changes-do-not-fit) |
| `crumpet-os-update rollback` | Makes the version before the next one to start |
| `crumpet-os-update again` | Tries the version that was left once more. Before the restart, it undoes `rollback` |
| `crumpet-os-update add`, `remove`, `newest`, `tested` | [Changes the system](#going-beyond-what-we-tested) |
| `crumpet-os-update automatic install`, `look`, `off` | [Whether updates come by themselves](#by-itself) |
| `crumpet-os-update seen ID` | Leaves this out of [`news`](#what-people-are-told) from now on |
| `crumpet-os-reset --erase-everything` | [Erases everything](#starting-over) and restarts twice, without asking |

In `status`, `failed` is a version that did not work and `went_back_from` one that a person left.
Neither is offered again by itself, so a version number is never used twice. But a version that was
left also has fixes in it, so whoever shows `went_back_from` should offer `again` beside it. It is
still on the device: nothing is downloaded, and it has a trial like the first time.

`looked` is when the server was last asked, in seconds since 1970, and `newest_seen` a version it had that
could be installed.

`held_back` is a tested version that the person's packages do not fit. Until they are changed the device
gets no fixes, so it should be shown, with [a way out](#when-the-changes-do-not-fit).

## Starting over

`crumpet-os-reset` makes the data partition anew at the next start. What comes back is the tested
system, without anything that was added to it:

1. If the version running has changes, the tested one it was made from starts next. It is either
   still installed, or copied from `/var/lib/crumpet-os/tested`. This takes no network, and up to a few
   minutes. If it fails, nothing is erased.
2. The start that erases does not count as one of its tries. If it does not work after that, the
   device goes back to the version with changes.
3. Once it works, the version with changes is removed.

If the version running has none, another one with changes that is waiting, or that one could go back to, is
removed before anything is erased.

What is erased is the key of the data partition, which is encrypted, and then the partition itself. So it
takes seconds and also works on a hard disk ([ENCRYPTION.md](ENCRYPTION.md)).

If the kept copy is missing too, erasing goes on and the packages stay, as nobody should be unable
to erase what is theirs. `status` then still lists them. The next `install` brings a copy again.

The data partition has a subvolume for `/home` and one for each person in it. They are made with the
partition: a device that was installed before this has ordinary folders until it is erased.

## Going beyond what we tested

Everyone starts with the tested system. Whoever is at the device may change it, with packages from
Arch Linux:

| Command | Does |
|---|---|
| `crumpet-os-update add PACKAGE...` | Adds packages, from the same day as the tested system |
| `crumpet-os-update remove PACKAGE...` | Takes away packages that were added |
| `crumpet-os-update newest` | Moves everything to what Arch has today. Run it again to do so again |
| `crumpet-os-update tested` | Undoes all of that |

The running system is not touched. `own-version` makes a new one out of the tested system and the
changes, on the system partition that is not running. It is version `TESTED.NUMBER`, such as
20261220.7.1, and has its trial at the next start like any update. If it does not work, the device
goes back by itself.

- **A new tested version keeps the changes.** `install` gets it into a folder, makes the changes
  to it, and installs the result. If they do not fit it, nothing is installed. See
  [below](#when-the-changes-do-not-fit).
- **Each version is made from the tested one**, never from the one before. So that one is kept in
  `/var/lib/crumpet-os/tested`, compressed, once somebody changes something. The first change needs
  6 GB free, later ones 3 GB. A new tested version with changes needs 3 GB, and as much more as it is
  larger than the older kept one that goes for it, which is about 6 GB in all when there is none.
- **Each version says itself what is in it**, in `/usr/lib/crumpet-os/own`. Going back a version
  goes back to its packages too. `status` has them as `tested`, `packages` and `newest`.
- **Packages carry Arch's signatures**, which are checked. What we sign is only the tested system.
- **Our own files stay ours.** An update of the systemd package would replace
  `import-pubring.pgp`, and the device would then take updates from others and not from us.
  Files like that are in `NoUpgrade` in `own-version`.
  What the TV leaves out of Arch's packages, `tv-tiles` takes out again after every change.

### When the changes do not fit

Then `install` prints the reason, and the device stays on its version, without our fixes. So that
Crumpet Market can say this, `status` and `check` have it as `held_back`, also after a restart:

```json
{"version": "20270110.3", "why": "Arch has no package called: sl.", "packages": ["sl"]}
```

`packages` are the added packages at fault. Any that Arch no longer has are in it. The others are
found by asking pacman about each of them alone, without installing anything. They are only named if
the update fits without them, so it is empty when two packages do not go together with each other,
when they bring the same file, or when `newest` itself is what does not fit.

| Command | Does |
|---|---|
| `crumpet-os-update install without PACKAGE...` | Installs the new version with the other changes. With none left, it is the tested version |
| `crumpet-os-update install tested` | Installs the new version with none of the changes |

Both take one restart. The version before still has all of the changes, to go back to.

A lost download, a full data partition or no network does not set `held_back`, as another try may
work. It is `null` again once that version or a newer one was installed, or the changes were changed.

### With Secure Boot on

The first `add`, `remove`, `newest` or `tested` then changes nothing, and says how to confirm this device's own key. After that restart
it works like on any other device: [SECURE-BOOT.md](SECURE-BOOT.md).

### What it cannot do

- One package cannot be newer than the rest, as Arch
  [does not support that](https://wiki.archlinux.org/title/System_maintenance#Partial_upgrades_are_unsupported).
  A newer app comes from Crumpet Market or Flatpak.
- Only packages from Arch's `core` and `extra`, and no second kernel.
- A service that a package brings is not switched on, as `/etc` is read-only.
- Packages for the tested system come from Arch's archive, which drops downloads. It is tried five
  times.

## Asking for a PIN

The first setup asks whether the device should want a PIN before it is changed or erased. Later it is
chosen, changed and switched off under "Updates and system" in the settings of Crumpet's home screens.
`crumpet-os-protect choose ask` or `choose open` keeps the answer. Nothing is asked until then.

| Asks for the PIN | Never asks |
|---|---|
| `add`, `remove`, `newest`, `install without`, `rollback`, `automatic off`, `again` for one with changes, `crumpet-os-reset` | `status`, `check`, `install`, `again` for a tested version, `tested`, `install tested`, `automatic install`, `automatic look` |

What never asks keeps the system tested and up to date. The PIN is there against programs and against
callers who talk somebody through a change, not against someone who has the device in their hands.

- **polkit asks, not the program.** It wants the PIN of `crumpet-owner`, a user nobody signs in as,
  through the password window of the session. Without such a window the change is refused. A program
  can't pass on an answer, but one that knows the PIN can type it, so nobody should tell it to one.
- **The question names what would change**, on our own home screens. Something else that asks at the same
  time is refused, and so is what cannot be shown. The person is told.
- **Only root can read what is kept**, in `/var/lib/crumpet-os/protection`: the choice, the PIN
  scrambled with scrypt, and how often it was wrong. Erasing takes all of it away.
- **After five wrong ones everybody waits**, 30 seconds and then twice as long each time, up to an hour.
  So a program can keep the owner waiting, too. The time is counted from the start of the device, as
  programs may set the clock, and after a restart it begins again. On a full
  disk the number is written over a place that was set aside for it. If even that fails, each start begins
  with an hour's wait.
- **A forgotten PIN is switched off on the [repair screen](../repair/README.md)**, after an hour in which
  anyone there can cancel it, and the files stay. No program of a person runs while that screen is
  there. The next start says that it was done, until that was read or a new PIN is chosen. While something needs the PIN (below), only erasing everything ends it that way. The lock
  screen's PIN on a phone has no such way, but its [password on a desk](../desk/README.md) has.
- **While something needs the PIN**, such as a child's profile, it has a file in `protection/needed-by`
  with a sentence saying what to do first. `choose open` is refused with that sentence.
- **systemd waits three minutes for the answer**, not 25 seconds, as a remote is slow
  (`20-crumpet-pin.conf`).

`crumpet-os-protect lock-screen` keeps the PIN of the lock screen the same way, and on a desk its password, which may have letters. The two are separate.

## The start menu

Holding a key while the device starts shows it, and an older version can be picked there. Changing
how a version starts (`e`) is switched off in `loader.conf`, as anyone with a keyboard could become
root with it. This does not stop someone who opens the device, or starts it from a USB stick.

## Signing

There are two keys. The main key only vouches for others, and stays off GitHub. The signing key
below it is in the secret `UPDATE_SIGNING_KEY`, on a GitHub environment that only `main` can use.
Devices know the main key, and each signature carries its word for the key that signed.

- **Making them:** `tools/release.sh make-key FOLDER`, once, on the maintainer's own computer. The
  public half goes in `keys/`. An image built without one takes no updates.
- **Moving the signing key:** `tools/release.sh new-signing-key keep-safe.asc FOLDER`. Devices that
  missed every update in between accept it too.
- **If the signing key is stolen:** moving it is not enough, as the old one still works. gpg calls
  a signature good even when its key has expired or was withdrawn. It takes a new main key: put its
  public half in `keys/` *instead of* the old one, and publish that version signed with the old key.
  Devices that miss that version can then only be updated by installing again.

## Trying it

`tools/test-updates.sh` installs, breaks and cuts off updates in a virtual machine. In seconds, and
without one, `tools/test-quiet.sh` checks when updates come by themselves and what people are told,
`tools/test-beside.sh` that [another system on the disk](DUAL-BOOT.md) is left alone, `tools/test-protect.py` how the PINs are kept, `tools/test-repair.sh` what the repair screen does, and `tools/test-data.sh` how the encrypted partition is
made, opened and erased.
