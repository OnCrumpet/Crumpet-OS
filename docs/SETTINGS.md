# Settings that belong to the device

The system is read-only, `/etc` included, and is replaced whole by an update. What a person sets for
the whole device is therefore on the data partition, where an update, going back a version and a
restart leave it alone. Erasing everything erases it too.

| Setting | Kept in | Changed through |
|---|---|---|
| Language and formats | `/var/lib/crumpet-os/settings/locale.conf` | `localectl set-locale`, or `org.freedesktop.locale1` |
| Keyboard | `vconsole.conf` and `xorg.conf.d` there | `localectl set-x11-keymap`, or the same service |
| Time zone | `localtime` there | `timedatectl set-timezone`, or `org.freedesktop.timedate1` |
| Name | `hostname` there | `hostnamectl set-hostname`, or `org.freedesktop.hostname1` |
| Networks and their passwords | `/var/lib/NetworkManager/system-connections` | `nmcli`, or `org.freedesktop.NetworkManager` |
| Password of the lock screen, on the desk edition | `/var/lib/crumpet-os/lock-screen`, for root only | Plasma's settings, or `crumpet-os-protect lock-screen` |
| Start code, on a phone | Beside the key of the [encrypted files](ENCRYPTION.md#with-a-start-code-on-a-phone) | The first setup, the settings of Crumpet's phone interface, or `crumpet-os-start-code` |
| Printers, on the desk edition | `/var/lib/crumpet-os/settings/cups`, seen as `/etc/cups` | Plasma's settings, or `lpadmin` |

Whoever is at the device may change these without a password
(`polkit-1/rules.d/51-crumpet-settings.rules`). What belongs to one person, such as the colours of
their desktop, is in their home folder as on any Linux system.

[Backup](../home/backup/README.md) keeps a person's files and contacts, and nothing of the table above. A new device
asks for it when it starts.

## How

- `/etc/localtime` and the others are links to the files above. Programs read them there as always.
- Flatpak looks only one step behind that link and took every zone for UTC. So
  `crumpet-os-zone.service` writes the zone's name to `/etc/timezone`, which Flatpak reads next, at
  each start and when the zone changes. An app that is open keeps its zone until it starts again.
- systemd's services replace a file whole. That would replace the link, in a folder that cannot be
  written to. So each is told the real place, with a variable that
  [systemd has for this](https://github.com/systemd/systemd/blob/v263/docs/ENVIRONMENT.md).
- systemd itself reads the name and the language before the data partition is there.
  `crumpet-os-settings.service` hands them to it again, before the network and the screen start.
- Plasma writes down the first language it starts in and keeps to it. So that a language chosen later
  for the whole device reaches it, `/etc/xdg/plasma-workspace/env/crumpet-language.sh` removes what
  Plasma wrote if the device's language is newer.

An app that writes to `/etc` directly still cannot. Neither can a person: accounts, passwords and
other files there are not covered.

## Languages

The image has the twelve languages of Crumpet Market, for every country that has them. Others are
left out because the texts of a C library for all languages are large, not for another reason: the
list is in `mkosi.postinst.chroot`.

English in a country that has no English formats of its own gets those of a country with the same clock
and date: Ireland, Australia or the United States. Which country it was is in
`/var/lib/crumpet-os/settings/setup/country`: "DE en_IE.UTF-8". It counts as long as that is the locale.

## The first setup

A new device asks for its language, the size of its letters, country, time zone, keyboard and network,
and on a TV whether phones may always find it, and what one likes to watch, which then stands first on the home screen. It does so
once, before its home screen or desktop starts for the first time. Arrows and OK are enough, and so are touch or a mouse.
Each answer is saved at once, through the same services.

It fits itself to what is there, and leaves out a page when there is nothing to choose: the time zone
in a country that has one, the keyboard on a TV or phone where none is connected, the network where a
cable is in use, and Bluetooth where there is none. What is connected is read from the kernel's list
and from Bluetooth, on the device itself, and is neither kept nor sent anywhere. The setup needs no account and no internet.

On a TV, a remote or controller that is not paired yet cannot choose anything. So when nobody has
pressed a key for 15 seconds on the first page and nothing is plugged in, the page says what to do, in
one language after the other: plug in a USB keyboard, mouse or controller, and pair the remote on the
page for devices. **Known gap:** a TV box that comes with nothing but a Bluetooth remote needs that
remote paired before it is sold, or a safe way to pair it here.

It can [read itself aloud](READING-ALOUD.md), and says so when nobody presses anything.

On a TV with more than one way out for sound, it asks where the sound should come out. Each one that is chosen plays three
notes, so nobody has to know what the plugs are called. A sound card often has a plug for the TV and
one for headphones and uses only one at a time, and PipeWire may start with the wrong one. So the page, and
Settings > Sound, also list the ways out that the card has switched off, except where it says that nothing is
plugged in, and choosing one switches the card over. WirePlumber keeps the choice.

The last page is also a place to practise: Home and holding Home can be tried there, and each says
that it was heard. OK goes on at any time.

- `crumpet-setup.service` runs it in a KWin of its own before the sign-in, on every edition. If it
  fails, or shows nothing within a minute, the sign-in follows all the same and it comes again at
  the next start.
- The size of letters goes to `~/.config/kdeglobals`, as the fonts that System Settings shows. On a TV
  it goes to the settings of Crumpet's own home screen, and is not asked when Plasma Bigscreen is
  chosen, which has one size.
- `crumpet-setup-keep.service` keeps its last page ("One moment") on the screen until the
  sign-in, by drawing where the kernel draws its console. Then `/usr/lib/crumpet-setup/cover` shows
  the same picture under all windows until the home screen or desktop has drawn. Where the kernel has
  no such screen, it is black for the first of those seconds.
- `/var/lib/crumpet-os/settings/setup/done` says that it was done. Remove that file to see it again.
- The program is in `home/setup`. `Setup.qml` has the pages, and `words/` the texts, one file for each
  language. A test fails when a text is missing from one.
- It asks whether [changes to the system need a PIN](UPDATES.md#asking-for-a-pin), and whether the
  lock screen wants one on a phone, or a password on a desk, only when nothing was chosen before. On a TV "Don't ask" is highlighted,
  as nobody expects to be asked for a PIN there. Elsewhere it is "Ask for a PIN".
- On a phone whose lock screen asks for a PIN, the next page offers a [start code](ENCRYPTION.md#with-a-start-code-on-a-phone)
  for the files. "Choose a start code" is highlighted. If one is chosen, its recovery key is shown until someone says that it is written down.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
