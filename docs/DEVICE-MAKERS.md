# Selling devices with Crumpet OS

You may, and need not ask or pay. This says what comes with it.

> **Not yet.** No release has been published, and nothing has been tried on a real device. Which
> codecs and other packages may be passed on everywhere is still being looked into.

| You want to | May you? |
|---|---|
| Put it on devices and sell them | Yes |
| Change our code and keep the changes to yourself | Yes, except for [what is under the GPL](LICENCES.md) |
| Add your own apps, drivers and looks | Yes |
| Say "Powered by Crumpet OS", or use the logo | As [TRADEMARKS.md](https://github.com/OnCrumpet/.github/blob/main/TRADEMARKS.md) says |
| Keep owners from changing the software | Hardly: see below |

## What you have to do

1. **Leave the licences in.** Most are in `/usr/share/licenses` in every image, ours in
   `/usr/share/licenses/crumpet-os`. Crumpet Market, Crumpet Browser, the lists of Chinese words and the filters for
   sharper video have theirs beside them. Remove none.
2. **Give buyers the source of what is under the GPL or the LGPL:** Linux, Qt, KWin, Crumpet Market, Crumpet Browser, Live TV and
   many more, in exactly the version on the device and with your changes to them. Keep it yourself. Do not count on
   Arch or on us still having it in some years.
3. **Let owners put changed versions on a device for the home.** The
   [GPL 3](https://www.gnu.org/licenses/gpl-3.0.html), section 6, asks that you tell them how, with any key it takes.
   Crumpet Market, Crumpet Browser, Live TV, sharper video and some basic tools of the system are under it. Nearly all
   of our apps use Qt, under the LGPL 3, which asks the same for Qt. So a device that is locked for good can't have any of these.
4. **Look at the [firmware](FIRMWARE.md).** Most of it may only be passed on unchanged and with its licence. Nvidia's for
   cards from before 2018 is only for operating systems under an open-source licence: leave
   `linux-firmware-nvidia` out if you close yours.
5. **Ask someone who knows the law where you sell.** Patents on video formats, rules for radio and for the safety of
   products, and how long you owe updates are not covered by any licence here.

## Updates

Devices take updates only from whoever holds the key in `keys/`. If you build your own images, put your key
there, and the address of your own releases in `mkosi.extra/usr/lib/sysupdate.d/`: [UPDATES.md](UPDATES.md). Then you
are the one who repairs security faults. With our images unchanged, updates come from us. Nobody has tried
yet to run updates of their own.

This is a reading of the licences and not legal advice.
