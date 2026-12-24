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
| Printers, on the desk edition | `/var/lib/crumpet-os/settings/cups`, seen as `/etc/cups` | Plasma's settings, or `lpadmin` |

Whoever is at the device may change these without a password
(`polkit-1/rules.d/51-crumpet-settings.rules`). What belongs to one person, such as the colours of
their desktop, is in their home folder as on any Linux system.

## How

- `/etc/localtime` and the others are links to the files above. Programs read them there as always.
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

## The first setup

A new device asks for its language, the size of its letters, country, time zone, keyboard and network,
once, before its home screen or desktop starts for the first time. Arrows and OK are enough, and so are touch or a mouse.
Each answer is saved at once, through the same services.

It fits itself to what is there, and leaves out a page when there is nothing to choose: the time zone
in a country that has one, the keyboard on a TV or phone where none is connected, the network where a
cable is in use, and Bluetooth where there is none. What is connected is read from the kernel's list
and from Bluetooth, on the device itself, and is neither kept nor sent anywhere. The setup needs no account and no internet.

On a TV, a remote or controller that is not paired yet cannot choose anything. So when nobody has
pressed a key for 15 seconds on the first page, the page says how to pair one, in one language after
the other, and connects a remote or controller that is ready to pair. Anyone near could offer one, so
it does nothing yet: it has to press six arrows that are shown on the screen. If it does not, gets them
wrong three times, or someone presses Back or the screen, it is forgotten and the next one has its
turn. Until it is gone, no key does anything else. After five strangers in a row there is a pause of
five minutes. A remote that was left without its arrows by a power cut is forgotten at the next
start, before the first page listens to anything. It is not done with what says that it is a
keyboard, nor while something that steers is plugged in: that could press the arrows for a stranger.

The first press of something that already works ends this for good. Bluetooth is then turned off
again, if this had turned it on and nothing uses it. Not tried with real remotes yet.

The last page is also a place to practise: Home and holding Home can be tried there, and each says
that it was heard. OK goes on at any time.

- `crumpet-setup.service` runs it in a KWin of its own before the sign-in, on every edition. If it
  fails, or shows nothing within a minute, the sign-in follows all the same and it comes again at
  the next start.
- The size of letters goes to `~/.config/kdeglobals`, as the fonts that System Settings shows. On a TV
  it goes to the settings of Crumpet's own home screen, and is asked only when that is chosen: Plasma
  Bigscreen has one size.
- `/var/lib/crumpet-os/settings/setup/done` says that it was done. Remove that file to see it again.
- The program is in `home/setup`. `Setup.qml` has the pages, and `words/` the texts, one file for each
  language. A test fails when a text is missing from one.
- It asks whether [changes to the system need a PIN](UPDATES.md#asking-for-a-pin), and on a phone
  whether the lock screen does, only when nothing was chosen before.
- The translations were written by Claude, and nobody who speaks these languages has read them yet.
