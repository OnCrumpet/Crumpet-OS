# What Crumpet OS sends by itself

The makers of Crumpet OS run no server for it. There is no account, and nothing reports how a device
is used or what goes wrong on it. On the TV, Settings > Privacy says this, and
the most important of what follows.

| What | Whom it asks | When | How to stop it |
|---|---|---|---|
| Updates | GitHub, where the releases are. With [packages of one's own](UPDATES.md) also `archive.archlinux.org`, or the two mirrors in `own-version` | Once a day while the device is on, every hour until GitHub has answered, and when somebody looks for one | `crumpet-os-update automatic off`, or Settings > Updates and system ([more](UPDATES.md)) |
| Whether there is internet | `ping.archlinux.org`, a server of Arch Linux | Every five minutes ([NetworkManager's own pace](https://networkmanager.dev/docs/api/latest/NetworkManager.conf.html)) | Settings > Privacy on the TV |
| The time | `*.arch.pool.ntp.org`, [servers that volunteers run](https://www.ntppool.org/) | When the network comes up, soon after that, then up to every 34 minutes ([systemd-timesyncd](https://www.freedesktop.org/software/systemd/man/latest/timesyncd.conf.html)) | `sudo systemctl mask --runtime --now systemd-timesyncd`, until the next restart |
| The weather, on the TV and the phone | The Norwegian Meteorological Institute | Only after a place was chosen, while the app or the weather on the home screen is in front. On the phone's home screen only once it was switched on there | Remove the place ([more](../home/weather/README.md#what-is-sent-and-to-whom)) |
| Radio, on the TV | [Radio Browser](https://www.radio-browser.info), a list of stations that volunteers run, and each station that is played | Only after somebody opened the radio in Listen: for the stations of the country, for what is looked for, and for a station that does not answer any more. It counts what is played only when that was switched on | Do not open it ([more](../home/radio/README.md#what-is-sent-and-to-whom)) |
| Podcasts, on the TV | GitHub, for the list of them, and whoever makes the podcasts that are on the screen or played | Only after somebody opened the podcasts in Listen, and for those that were kept or played there: the whole list, once a week at most, so GitHub does not learn what is looked for. The pictures, the episodes and the sound come from the makers of each podcast | Do not open them ([more](../home/radio/README.md#what-is-sent-and-to-whom)) |
| "Find something", on the TV | YouTube, or the search engine chosen in Crumpet Browser (Google, unless it was changed) | Only after somebody typed a sentence there, and then chose that place, or asked only to open YouTube, which then gets no words. What the sentence means is worked out on the TV. "Play some jazz" opens the radio at that kind of station, as in the row above. Crumpet Market gets words too, when it is chosen, and says itself what it sends | Do not choose these places ([more](../home/README.md#finding-something)) |
| Understanding speech, on the TV | `huggingface.co` and its servers for downloads (`hf.co`), for one download | Only after somebody chose "Download" in "Find something" or switched it on. What is said never leaves the TV | Settings > Privacy > Understand what you say. That erases it too |
| Backups | The place that the person connected in Backup: a Nextcloud, a network drive, another computer or rented storage | Only after that: every hour whether it is there once a backup is due, and the backup itself, locked with the person's code. Beside it, the name of the device and the time of its last backup can be read without the code | Backup > The place and its code > Stop backing up there ([more](../home/backup/README.md)) |

Whoever is asked sees the internet address of the device, as with everything on the internet. GitHub also
counts how often a file of a release was downloaded, and shows that number to everybody.

- **Names of websites** are looked up by the service that the network at home names, mostly the router. If it
  names none, systemd-resolved uses Quad9, Cloudflare or Google
  ([its fallback](https://www.freedesktop.org/software/systemd/man/latest/resolved.conf.html)).
- **Apps** decide themselves. [Crumpet Market](https://github.com/OnCrumpet/Crumpet-Market/blob/main/PRIVACY.md)
  and [Crumpet Browser](https://github.com/OnCrumpet/Crumpet-Browser/blob/main/PRIVACY.md) say what they send.
- **Plasma**, on the desk and in Plasma Bigscreen, can report how it is used to KDE. KDE leaves that
  [switched off](https://community.kde.org/Policies/Telemetry_Policy) until somebody wants it.
- **Phones and computers at home** reach the TV as [remote/](../remote/README.md) and
  [cast/](../cast/README.md) say. For casting, the TV tells everyone on the network its name, and a number made up to know it again, only while
  "Cast to this TV" is open or something is shown, unless somebody said in the first setup, in that app or under Settings > Network that it always may. On the desk and in Plasma Bigscreen,
  [KDE Connect](https://userbase.kde.org/KDEConnect) runs too. It is KDE's way to link a phone: it tells the
  network at home that the device is there, and anyone on that network can ask to pair with it. Pairing needs a
  yes on the device. Crumpet's own home screen does not start it.

`tools/checks/tv/privacy.sh` looks in each TV image whether the two servers above are still the ones. Nothing
notices by itself when a new part of the system starts to ask somebody: whoever adds one adds it here
and to `privacyLines()` in `home/ui/SettingsPage.qml`.
