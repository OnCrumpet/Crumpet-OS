# Encrypted files, apps and settings

Everything a person has on the device is on one partition, `crumpet-data`, mounted as `/var`. It is
encrypted from the first start. That is for **erasing**: only the key has to be destroyed, which takes
seconds on any disk, also on a hard disk that would otherwise keep old files until something else is
written over them.

**It does not protect a stolen device.** The key is locked with the word `crumpet`, which is no secret, so
the device starts without asking. Whoever has the disk can open it. LUKS has room for more keys, so a PIN
or a security chip could take that word's place later, without encrypting anything again.

## How it works

| Moment | What happens |
|---|---|
| First start | `systemd-repart` makes an empty partition called `crumpet-new`. `/usr/lib/crumpet-os/data open` encrypts it, puts btrfs and the home subvolumes in it, and only then calls it `crumpet-data`. If the power goes before that, the next start does it all again |
| Every start | `crumpet-os-data.service` opens it as `/dev/mapper/crumpet-data`. If that fails, the repair screen comes at once |
| Erasing | At the restart, `prepare-partitions` writes zeros over the 16 MB with the key (`data forget`). Then `systemd-repart` makes the partition anew. Those of [another system](DUAL-BOOT.md) stay |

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
sudo cryptsetup open /dev/disk/by-partlabel/crumpet-data files   # the passphrase is: crumpet
sudo mount -o ro /dev/mapper/files /mnt                          # homes are in /mnt/home
```

## Test images from before this

Their partition is not encrypted, and cannot be opened by a version that expects it. Install those anew.
There was no release before it.
