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
