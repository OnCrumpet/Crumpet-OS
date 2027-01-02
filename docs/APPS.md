# Apps that come with Crumpet OS

Crumpet Market and Crumpet Browser come with every edition. This is about the rest: what a person
needs on the first day and those two do not do.

## How one is chosen

1. **A good free app exists, and needs no changes.** It is used as its maker ships it. A separate
   program on the same disk keeps its own licence and does not change ours
   ([GNU's explanation](https://www.gnu.org/licenses/gpl-faq.html#MereAggregation)).
2. **It would need large changes.** Then it is written new, for Crumpet OS. A changed copy of a
   GPL program stays under the GPL, and has to be kept up with the original for ever.
3. **It has to work with a remote.** Written new as well. Apps for a mouse or a finger are not put on the TV.

What not everyone needs, or what is large, is left to Crumpet Market: office programs, mail, games.

## Every edition

| For | App |
|---|---|
| Backups to a USB drive, a Nextcloud, a network drive, another computer or rented storage, and getting them back | Backup, [written for Crumpet OS](../home/backup/README.md) on top of restic and rclone |
| Photos, files and contacts from the computer or phone someone had before | Move in, [written for Crumpet OS](../movein/README.md) |

Those that move things from an old device elsewhere are made for one pair of systems, or need something installed on the
old device. This one needs only a browser there.

For backups there are Déjà Dup, Pika Backup and Kup. They want a mouse, so rule 3 applies.

## Desk

| For | App |
|---|---|
| Pictures, documents, films, music | Gwenview, Okular, Haruna, Elisa |
| Zip files, text, sums, screenshots | Ark, Kate, KCalc, Spectacle |
| What the computer is busy with | System Monitor |
| Bluetooth, and a phone | Bluedevil, KDE Connect |
| Time, weather | KClock, KWeather |
| Printing | CUPS, with Plasma's page for printers |
| Scanning | Skanpage |
| Formatting a stick, a memory card or a disk on a cable | Format, [written for Crumpet OS](../desk/format/README.md) |
| Saver, balanced or performance; where the battery stops charging | Plasma's battery menu and energy settings, with power-profiles-daemon |

Most printers and scanners of the last years need no driver, by cable or over the network. For
older ones a person adds the maker's package.

## Phone

| For | App |
|---|---|
| Pictures, camera, music | Koko, Plasma Camera, Elisa |
| Time, sums, dates | KClock, Kalk, Calindori |
| Weather | Our own, in `phone/weather` |
| Recording sound | KRecorder |
| Calls, texts, contacts | Plasma Dialer, Spacebar, Phonebook |

KDE makes the last three as well, but Arch has no packages of them, so the image build makes them.
[CALLS.md](CALLS.md) says how, and what was not tried without a real phone.

## TV

| For | App |
|---|---|
| Photos and home videos, on the device, from a phone or a USB stick | Crumpet Photos, [written for Crumpet OS](../home/photos/README.md) |
| Answers when someone is stuck, without internet | Crumpet Help, [written for Crumpet OS](../home/help/README.md) |
| Weather, timers, alarms | Weather and clock, [written for Crumpet OS](../home/weather/README.md) |
| Films and series of your own with their covers, on the device, a USB stick and in shared folders at home | Crumpet Films, [written for Crumpet OS](../home/films/README.md) |
| Radio and podcasts over the internet, and your own music on the device, a USB stick and in shared folders at home | Listen, [written for Crumpet OS](../home/radio/README.md) |
| Your own files, on the device and in shared folders at home | Crumpet Files, [written for Crumpet OS](../home/files/README.md) |
| Films, music, photos and a computer's screen from other devices | Cast to this TV, [written for Crumpet OS](../cast/README.md) |
| Television from an aerial, with a USB tuner | Live TV, [written for Crumpet OS](../home/live/README.md) |

The apps for this that exist want a mouse or a finger, so rule 3 applies.

## Changing the list

Each edition has a file `mkosi.profiles/EDITION/mkosi.conf.d/apps.conf`. Add the package there, and
to the list in `tools/check-inside.sh`, which opens every app once. Look at two limits: the
system has 6 GB on a device, and a release file can be 2 GiB on GitHub.
