# Encrypted files, apps and settings

Everything a person has on the device is on one partition, `crumpet-data`, mounted as `/var`. It is
encrypted from the first start. That is for **erasing**: only the key has to be destroyed, which takes
seconds on any disk, also on a hard disk that would otherwise keep old files until something else is
written over them.

**It does not protect a stolen device**, unless a passphrase was chosen while installing, or a start code on a phone.
The key is locked with the
word `crumpet`, which is no secret, so the device starts without asking. Whoever has the disk can open it.

## With a start code, on a phone

The first setup offers it to whoever locks the screen with a PIN, and Crumpet's own phone interface has it under
Settings, Lock screen. In a terminal it is `crumpet-os-start-code`, also for Plasma Mobile, whose settings do not have it.

| | The PIN of the lock screen | The start code |
|---|---|---|
| When | Each time the phone is woken | Only after a restart, before anything else |
| Length | 4 digits or more | 10 digits or more |
| Against | Whoever picks the phone up | Whoever takes it apart, or starts another system on it |
| Forgotten | Only erasing helps | The recovery key opens the files |

**Why not the PIN for both:** a phone that only has this to go by can be copied and tried out elsewhere, as often as one
likes. Phones with Android or iOS leave the counting to a chip, which Linux cannot use on the phones we know of. A
guess costs as much as the key was made slow (argon2id, 512 MB, about two seconds on the phone itself). In 2026 eight
of the fastest graphics cards together tried [490 a second](https://specopssoft.com/blog/does-argon2-mean-password-uncrackable/)
with settings that are not told. At that speed all PINs of 6 digits take half an hour, and all codes of 10 digits
230 days. 12 digits take more than sixty years. That is for digits without a pattern. The simplest patterns are
refused, a birthday is not.

**The recovery key** has 30 digits and is made by chance. It is shown once, to be written down. Each new start code comes
with a new one, and the old one stops working. Whoever loses both loses the files: there is no other way in, for us neither.

**The first code needs the PINs** of the system and of the lock screen, those there are. Otherwise anyone who
holds the open phone for a minute, or a program on it, could lock the files with a code that nobody else knows. With
neither PIN nothing stops that, just as nothing stops them from deleting the files.

What it means to have one:

- After a restart the phone asks for it with a page of digits. Nobody is called back or woken until then:
  **no calls come in, no alarm rings**. The page goes dark after a minute, and the power button or a touch lights it again.
- **Emergency calls** go from that page, without the code, and nothing else can be called there. It uses
  `/usr/lib/crumpet-os/emergency-call`, and has no button for them where that is missing. **On no real phone was this
  tried**, and whether both sides hear each other is not known: the desktop's sound has not started by then.
- Nobody can call back before the files are open, the emergency services neither.
- The page is in the language that the phone had when the code was chosen.
- "Forgot the start code?" there takes the recovery key, or erases everything. Erasing waits for an hour in which
  anyone can cancel it, with the screen lit, as on the repair screen without the PIN: whether there is one is among the files that are locked.
- The settings show the recovery key for a quarter of an hour at most, or whoever holds the open phone later could read it.
- A phone that is on and only locked has its files open. Somebody who can get past the lock screen, or read the memory
  of a running phone, needs no start code.
- It protects the files, not the system. Somebody who had the phone in their hands could have put a system there that
  writes down what is typed. Only Secure Boot would show that.
- A memory chip may keep an old copy of a spot that was written over. So the key that was locked with no secret could
  still be found by someone who takes the chip apart. Every phone begins with such a key, also one whose code was chosen in
  the first setup. Encrypting
  everything anew would end that, and is not offered yet.
- Going back to a version from before there were start codes does not work while there is one: that version cannot ask
  for it, and shows its repair screen. Switch the code off first. No such version was ever published.

### How it is kept

`crumpet-os-start-code` hands what was typed to `/usr/lib/crumpet-os/start-code`, which runs as administrator. It adds a
key for the code twice and one for the recovery key, and then writes a token beside them that says which is which
(`crumpet-start-code`, in the LUKS header). That is one write, and from then on the start asks. Then it destroys all other
keys. If the power goes before the token, all is as it was. If it goes after, `data` destroys what is left over at the
next start, once the right code was typed. `tools/test-start-code.py` cuts it off at every one of these steps.

At the start `data open` sees the token and runs `ask-start-code`, which draws with the
[repair screen's](../repair/README.md) program, as no desktop is there yet.

## With a passphrase

The [installer](INSTALLING.md) offers it under "Advanced". The key is then locked with that instead, and made slow to
guess (argon2id, 512 MB).

- It is asked for at every start, in plain letters on the screen. That needs a keyboard, and takes it as an English one,
  as what the person set is among the files that are still locked.
- The start waits for as long as it takes, and only then counts how long the rest of it may take
  (`crumpet-os-deadline.service`).
- Switching the device off twice at that question, right after an update, can take it back to the version before. The
  files are not touched by that.
- It protects the files, not the system: that is the same on every device, and someone who had the device in their hands
  could have put another one there. Whether the system is ours would take Secure Boot, which is not there yet.
- Erasing the device takes the passphrase away with the files. What is made anew starts without asking.
- It cannot be changed in Settings yet. In a terminal, and not while files move to the room of an old system: `sudo cryptsetup luksChangeKey PARTITION`, twice, as the key is
  there twice.

## How it works

| Moment | What happens |
|---|---|
| First start | `systemd-repart` makes an empty partition called `crumpet-new`. `/usr/lib/crumpet-os/data open` encrypts it, puts btrfs and the home subvolumes in it, and only then calls it `crumpet-data`. If the power goes before that, the next start does it all again |
| Every start | `crumpet-os-data.service` opens it as `/dev/mapper/crumpet-data`. If that fails, the repair screen comes at once |
| Erasing | At the restart, `prepare-partitions` writes zeros over the 16 MB with the key (`data forget`) and calls the partition `crumpet-new` again. So it is made as at the first start, and keeps its place and size. Those of [another system](DUAL-BOOT.md) stay |

- LUKS2, with a random key. AES-XTS with 512 bits, or Adiantum on processors that cannot do AES by
  themselves, such as the one of a Raspberry Pi 4. It is chosen when the partition is made.
- The key is there twice, in two places, and so is what describes it. `data` goes through all of them, as
  `cryptsetup` gives up at a spot that the disk cannot read. So one bad spot does not cost everything.
- The disk is told which parts are empty (`allow-discards`), which SSDs need to stay fast. Someone with
  the disk can see how full it is.
- An SSD or a memory card may keep an old copy of a spot that was written over, where only taking its
  chips off reaches it. So a last small risk remains there, as with everything that erases by writing.

## Opening it on another computer

For rescuing files from a device that does not start any more, on any Linux with `cryptsetup`:

```sh
sudo cryptsetup open /dev/disk/by-partlabel/crumpet-data files   # the passphrase is: crumpet, or your own
sudo mount -o ro /dev/mapper/files /mnt                          # homes are in /mnt/home
```

## Test images from before this

Their partition is not encrypted, and cannot be opened by a version that expects it. Install those anew.
There was no release before it.
