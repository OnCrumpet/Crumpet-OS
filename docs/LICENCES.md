# Licences

This page is also in every image, where its links to other files do not work: they are on
[GitHub](https://github.com/OnCrumpet/Crumpet-OS/blob/main/docs/LICENCES.md).

What is written for Crumpet OS is under the [Apache License 2.0](../LICENSE): programs, scripts, texts,
pictures and music. Anyone may use it, change it, sell devices with it, and keep their changes to
themselves. Whoever passes it on keeps the licence and [NOTICE](../NOTICE) with it, and marks the files they
changed. Until January 2027 it was under the GPL-3.0-only.

It does not cover the name and the logos:
[TRADEMARKS.md](https://github.com/OnCrumpet/.github/blob/main/TRADEMARKS.md). What someone who sells
devices has to do is in [DEVICE-MAKERS.md](DEVICE-MAKERS.md).

## What in this repository is under another licence

| Where | What | Licence |
|---|---|---|
| `upscaler/` | Sharper video, an effect that is built into KWin with KWin's own classes. KWin is under the GPL | [GPL-3.0-only](../upscaler/LICENSE) |
| `mkosi.profiles/phone/calls/*.patch`, `contact-pictures.h` | Repairs for KDE's apps for calls and texts, to offer to KDE | Those of each app. The `.h`: GPL-2.0-only or GPL-3.0-only |
| `home/chinese/` | Words of jieba and sounds of pypinyin | MIT. [The notices](../home/chinese/README.md) |
| `home/chinese/` | Traditional signs of OpenCC | [Apache 2.0](../home/chinese/apache-2.0.txt) |
| `home/weather/places/` | Towns of GeoNames | [CC BY 4.0](../home/weather/places/README.md) |
| `remote/page/nacl.js` | TweetNaCl.js | Public domain |
| `home/music/`, `home/clicks/` | The single recorded notes in the music and the sounds | [CC0 1.0](../home/music/README.md) |

## What a finished program is under

Our code may be Apache 2.0 and a program made from it still fall under the GPL, because of what it is
built with. That holds for two:

- **Live TV** (`crumpet-live`), because it has mpv and FFmpeg in it, which Arch builds under the GPL.
- **Sharper video**, as above. Its two trained networks are fetched when an image is built:
  [FSRCNNX](https://github.com/igv/FSRCNN-TensorFlow) (LGPL-3.0-or-later) and
  [Anime4K](https://github.com/bloc97/Anime4K) (MIT). Their notices are in the filters made from them.

`crumpet-photos-open`, which opens videos and photos for Crumpet Photos, loads FFmpeg and x265 when it
runs, and is best treated the same way. The others use Qt and KDE's libraries under the LGPL: they can be under any
licence, as long as the owner of the device can exchange those libraries. The home screen and the phone remote also hold code that is
generated from KDE's description of an interface (`fake-input.xml`, LGPL-2.1-or-later).

Images that are signed for Secure Boot start with Debian's [shim](SECURE-BOOT.md) (BSD-2-Clause), as Debian built it. Its notice is in
`/usr/share/licenses/crumpet-os/shim`.

An image holds hundreds of programs besides ours, each under its own licence: Linux, KWin, mpv,
[firmware](FIRMWARE.md), and Crumpet Market and Crumpet Browser, which are GPL-3.0-only.

## Adding something

What is sent in as a pull request comes under the Apache License 2.0 too, as its section 5 says. Code under the
GPL or the LGPL can't be copied into ours, not even a few lines, and not rewritten from it either. If something of
others is needed, use it as a program or library of its own, and when a file of theirs has to be in here,
add it to the table above with its licence.

This is a reading of the licences and not legal advice.
