# Crumpet Backup

Keeps a copy of a person's photos, files and contacts on a USB stick or disk, in a Nextcloud, on a network
drive, on another computer or in rented storage, and puts them back, also on another device. With a USB drive it needs
no account, no server and no internet. It is on every edition.

"Backup" is a working name.

![Setting it up](../pictures/backup-setup.jpg)
![Choosing what to put back](../pictures/backup-what.jpg)

## What it does

- **Set up:** one page with everything filled in: what is saved, where, how often, and who can open it. The person
  changes what they like and presses "Back up". Nothing is saved before that. What is on the drive stays.
- **Where:** a USB drive; a Nextcloud, which the person allows on their phone by scanning a code; or a network drive
  (NAS), with its address, name and password. Under "More places", for people who know their way around: another
  computer with SSH (SFTP), and storage that is paid by the gigabyte, such as Backblaze B2, Amazon S3 or Wasabi.
- **Back up:** every day or every week while the drive is plugged in or the place can be reached, or only when asked.
  Only what changed is written. Not over a connection where data is limited. After two weeks without a backup it
  reminds, once in two weeks.
- **Put back:** everything, or some folders, into one new folder called "From the backup of" and the day. Nothing that
  is on the device is changed. From there the person moves things where they want them.

| Kept | Not kept |
|---|---|
| Everything in the home folder that is not hidden: photos, documents, music, saved games that lie there | Settings of apps, sign-ins, and games that apps save among their settings |
| Contacts and added fonts | Wi-Fi networks and passwords, and the apps themselves |
| | What is on another disk, in a Btrfs subvolume of its own or behind a link to a hidden folder. The app names it |

The app says so before the first backup and before putting back, so that nobody erases a device counting on
them. An earlier draft of this program did put settings back. Reviews found again and again how a prepared drive, or a second
try, could do harm that way, so that is left for a version of its own. They are not saved meanwhile either: they
hold passwords, and their form may change.

Older backups go by themselves. The last three stay, and one for each of 7 days, 5 weeks and 12 months.

## Without Crumpet OS

The backup is an ordinary [restic](https://restic.net) repository, in the folder "Crumpet Backup/data" on
the drive. restic is free, for Windows, macOS and Linux, and opens it with the code as password, without
the spaces: `restic -r "Crumpet Backup/data" restore latest --target FOLDER`. A drive without a code needs
`--insecure-no-password` as well. A text file on the drive says so.

## How it is made

| File | What it does |
|---|---|
| `engine` | Everything but the screen, as `/usr/lib/crumpet-home/backup-engine`. Its first lines list the commands. Answers in JSON |
| `src/`, `ui/` | The app. It asks the engine and shows the answer |
| `session/` | The hourly look whether it is time |
| `words/` | The texts in eleven languages besides English |
| `tests/` | Backs up and puts back with the real restic. A test fails when a text is missing |

- **restic, unchanged.** It is BSD-licensed, so it does not tie Crumpet OS down, and it encrypts, checks and keeps
  equal pieces once. A format of our own would have to earn the trust that this one has. The apps that exist on
  top of such tools want a mouse, and are GPL.
- **No administrator's rights.** It runs as the person. The home folder is a Btrfs subvolume of theirs, so they
  may take a snapshot of it: all files as they were at one moment, while apps go on writing. Without
  Btrfs the files are read one after the other.
- **The code** is random, about 63 bits, with a last digit that finds typing mistakes. It is shown once and
  kept nowhere. Each device gets a key of its own, in `~/.config/crumpet-backup`, so the code is only needed on
  a new one. A new code ends the old one as soon as the person says that they have kept it. If a drive cannot be written to, not even such a key, the typed code
  stays in memory until the restart.
- **A power cut** can come at any moment. What is put back is fetched beside the home folder first. Giving the
  finished folder its name is one step, so it is there whole or not at all.
- **Places on the network** are reached with [rclone](https://rclone.org) (MIT), through restic's own way to use it.
  A mounted Nextcloud lost restic's data when it was tried. A place always gets a code, as others can read what lies
  there. Its password is encrypted by systemd with a key of this device. Nextcloud gives the app a password of its own,
  so Backup never sees the person's.
- **Another computer** shows its key before the password goes there, and the person can compare it. From then on only
  the computer with that key gets anything. rclone tells the key only after signing in, so libssh (LGPL) asks for it.
- **Whether a computer is full** only trying tells: OpenSSH says no more than "Failure", and part of what it calls free is
  kept for its administrator. So Backup tries to write 128 MB there, only after something failed, and deletes them again.
- **In rented storage nothing is renamed.** It would be copied file by file, and a cut would leave two halves. A new
  backup gets a folder with the next number, and the old one stays where it is.
- **Fetching from rented storage can cost money.** Each backup reads back what it sent and 32 MB more, so that it is
  known to have arrived. In Backblaze B2, what is deleted is really gone, and not only
  hidden and paid for: that is why it is reached in its own way and not in Amazon's. Only of the small file with the
  names of the devices, which is written anew each time, B2 keeps the older ones.
- **[RULES.md](RULES.md)** says what must always hold, and what happens where each step is cut off or fails.
  `tests/rules.py` makes every single step fail, or be the last one, and checks them.
- **A drive can be anyone's.** What is written on one comes in through three functions of `engine` and nowhere else:
  `described`, `labels` and `top`. What leaves them has the shape that the rest relies on. A drive
  with a link or a pipe where the backups are is not used at all.
- **Side steps never end the main one.** Tidying up, reminding and emptying a snapshot go through `aside`. A putting
  back that fails is said, and keeps no backup from being made.
- **A dying drive, or one that pretends to be larger,** is noticed: all that a backup wrote is read back from the
  drive itself, and 128 MB of what was there before. That makes a first backup take longer. It was tried with a disk
  that lost a part below the file system: the device's memory still called the file whole. From a drive with bad
  spots everything that can still be read comes back, and the app says how many files did not.

## What it does not protect against

- Apps run as the same person. A hostile one could read the device's key, or delete the backups while
  the drive is plugged in. A drive that is only plugged in for the backup is safer.
- A backup without a code can be read, and also changed, by whoever has the drive. They could also put an
  imitation of the drive in, and the next backup would go there.
- A new code shuts out the old one, not the devices that were already opened with it.
- Someone who changes the drive while Backup works with it, from a program on the same device.
- A prepared drive with a pipe among the pieces of its backups makes Backup wait. Stop ends it.
- Who watches the TV sees the code when it is shown.
- One drive beside the device is lost with it in a fire. Use a second one, and keep it elsewhere.

## Not there yet

- Settings of apps, Wi-Fi networks and the list of apps: see above.
- Storage and another computer were tried with rclone in their place, never with a real provider. Backblaze B2 was not
  tried at all, as nothing can stand in for it. Storage at home without https is not accepted.
- Tried in virtual machines only, with a pretend stick: no real drive, TV or phone.
- A drive with spots that the hardware cannot read: tried with damaged files only. restic tries again for up to
  a quarter of an hour, so putting back can take long.
- Google Drive, OneDrive and Dropbox: we have to register with each of them first. Of network drives only those that
  speak SMB, as Windows does, or SFTP, and no signing in to another computer with a key file. A new
  password there means connecting the place again. A device that was erased starts a new folder beside its old
  one, which stays until somebody deletes it.
- The first setup does not offer to put a backup back. Open Backup after it.
- A drive that was formatted on Linux for another user cannot be written to.
- Only the backup of a whole folder of the home can be put back, not a single file from the app.
- The app is not read aloud yet.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
