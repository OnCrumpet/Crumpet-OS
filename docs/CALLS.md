# Calls, texts and contacts

The phone edition has KDE's apps for these. Arch has no packages of them, so the image build makes
them from KDE's source.

| App | What for | Licence, as its files say |
|---|---|---|
| [Plasma Dialer](https://github.com/KDE/plasma-dialer) | Calls | GPL-2.0, GPL-3.0 or later ones KDE accepts; parts LGPL |
| [Spacebar](https://github.com/KDE/spacebar) | Texts | The same |
| [Phonebook](https://github.com/KDE/plasma-phonebook) | Contacts | The same |
| [KPeopleVCard](https://github.com/KDE/kpeoplevcard) | Keeps the contacts, a file for each | LGPL-2.1 or later |

They are programs of their own, so their licences do not reach the rest of Crumpet OS. What they ask
for is their source with our changes: a release has both, in the copy of the packages.

Arch does have GNOME's Calls and Chatty, under the GPL as well. KDE's were chosen because an
incoming call shows over KDE's lock screen, which both of our phone interfaces use, and because they
look like the phone's other apps.

## How it is put together

- `mkosi.profiles/phone/calls/sources` says which versions, with the sum of each archive.
  `fetch-apps.sh` gets them and `build.chroot` makes them, for a PC or for ARM.
- The `.patch` files there are our changes. Each says why. `contact-pictures.h` belongs to three of
  them: without it the apps crash now and then, also in the middle of a call.
- [ModemManager](https://modemmanager.org) talks to the modem. NetworkManager switches the modem on.
- Contacts are in `~/.local/share/kpeoplevcard`, texts in `~/.local/share/spacebar`.

**Moving to newer versions:** change them in `sources` together with `Snapshot` in `mkosi.conf`. Plasma
Dialer and Spacebar go with the version of Plasma. On ARM, where packages are always the newest,
they may have to follow sooner.

**Packages that people add:** newer packages from Arch may not fit these programs. The updater looks,
and changes nothing if calls would stop working.

## Trying it without a phone

Every build does, with `tools/checks/phone/calls.sh`. `tools/modem.py` is a pretend modem with a pretend network, and `tools/check.py`
connects it to the virtual machine. The real ModemManager uses it like any other. Checked are a call
out, a call in, one while the phone is locked and its screen dark, a text each way, that a number gets
its name, and that none of the apps crashed.

No call or text can leave it. Use only numbers that belong to nobody, such as 555-0123, and never one
for emergencies. Where a test needs one that counts as such, it is 555012: only the pretend SIM card says so.

## What only a real phone can show

- Sound: whether both sides hear each other, and the change between earpiece, loudspeaker and headset.
  The virtual machine has no microphone, and there the Mute button shows as switched on
- Whether the screen turns off at the ear with the phone's own sensor. Here [a stand-in](../phone/ear/README.md) says
  when it is near
- Calls over 4G and 5G (VoLTE). Many networks have switched off what calls used before, and without it
  a phone may not be able to call at all
- **Calls to emergency numbers.** The lock screen has a button for them ([how it works](../phone/emergency/README.md)),
  but only a pretend modem ever took one. Do not rely on Crumpet OS for that
- Whether the phone wakes from sleep for a call or a text
- Picture messages (MMS), a SIM card with a PIN, two SIM cards
