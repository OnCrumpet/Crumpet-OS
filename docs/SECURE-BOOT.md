# Secure Boot

A PC with Secure Boot on only starts what is signed with a key that its firmware knows, and that is Microsoft's. So
Crumpet OS starts through a small program that Microsoft has signed, the **shim**, which then trusts our key:

```
firmware ── knows Microsoft's key ──> shim ── knows our key, once a person confirmed it ──> start menu ──> start file
```

**Releases do not do this yet.** Only images built with `test` are signed, with a throwaway key. Releases need
Secure Boot switched off until there is a real key ([below](#before-a-release)).

## The shim is Debian's

Each shim has the key of whoever had it signed built in, and one list that the owner of the PC adds to, the MOK list.
We use the second. So any signed shim would do, and nothing has to be reviewed by Microsoft.

| Shim, looked at on 2 January 2027 | Microsoft's key of 2011 | Of 2023 |
|---|---|---|
| **Debian 13, 16.1-2~deb13u1** | yes | yes |
| Fedora 16.1-6 and 16.1-7, AlmaLinux 10 16.1-4 | yes | yes |
| Fedora 44's, 16.1-5 | yes | no |

Older PCs only know the first key, and new ones may only know the second. Debian's has both, stays available at the same address,
and its licence (BSD-2-Clause) lets us pass it on. `fetch-apps.sh` gets it, and what shows the blue screen (MokManager),
as Debian built them.

## What a person sees

Once, when our key is not known yet. Nobody can do it for them, which is the point of it.

1. The device restarts, and a blue screen says "Press any key to perform MOK management". After a minute it goes on by itself.
2. Enroll MOK, Continue, Yes, the code of four digits that Crumpet OS or its installer showed, Reboot.

It needs something with arrows, Enter and digits that works before the system runs: a USB keyboard, or a remote whose
receiver acts as one. A Bluetooth remote or a game controller will most likely not do, as no system is there to connect
it. That was not tried. For a TV, plug in a keyboard once, or leave Secure Boot off.

Without a code, such as on a disk that an image was written to: the shim says "Security Violation". Press Enter, a key, then
Enroll key from disk, the start partition (on a PC with several disks there are several), `crumpet-os.cer`, Continue, Yes, Reboot.

## For the installer

`/usr/lib/crumpet-os/secure-start` does all of it. Its first lines say what it prints.

- `put FOLDER` **after** `bootctl install`, which writes the start menu over the shim.
- `ask` queues our key and prints the code. The firmware keeps the request, so it can be made from another Linux.
- After the confirmation the firmware starts the first system of its list. "Start this once" (BootNext) is used up by then.
  So have the key confirmed first, and set BootNext afterwards.
- Nobody answered: the request is gone, and `ask` makes a new one.
- **Never start our start menu before the key is trusted.** The shim's error waits for a key.

## Updates, and versions made on the device

| What starts | Signed by | When it is not trusted |
|---|---|---|
| A tested version | Us, when it is built | Two tries, then the version before starts, as with any fault |
| One with a person's packages (`own-version`) | The device, with its own key in `/var/lib/crumpet-os/start-key` | It is not made. `add` and the others first ask for the key to be confirmed |
| A newer start menu | Us | It is left out, and the one that works stays |

- The device's own key is made with the first version that is made here, in a signed image also while Secure Boot is off.
- **Switching Secure Boot on later:** our key has to be confirmed then, from the disk as above. Somebody who has added packages also confirms
  `this-device.cer`, which lies beside it, **before choosing Reboot**: the blue screen does not come back by itself for a version that is refused. Or they go back to the tested version first, with `crumpet-os-update tested`.
  A version that was made by an image without signatures is not signed either, so going back is the only way there.
- **Erasing everything** takes the device's key away, and the next change makes a new one. The firmware goes on trusting the old one.
  `mokutil --delete` with the old certificate (`this-device.cer` on the start partition, until the next change) takes it out, also through the blue screen (as its manual says, not tried). Worth doing before the PC is sold if somebody
  may have copied the key.
- systemd's own update of the start menu knows no shim. `secure-start update` replaces it. It does nothing while a version is on trial, and brings a repaired shim too.
  Another shim gets a higher number in `fetch-apps.sh`. An older one never replaces it, also after going back a version: a newer shim can
  have told the firmware to refuse older ones, and then nothing would start.

## What it protects, and what not

- **It is there so that nobody has to change the firmware's settings.** It protects the start menu, the kernel and the small system that starts first.
- **The system partition is not checked.** Somebody with the disk in their hands can still change it. That would take dm-verity,
  and a place for it on the disk.
- **The kernel does not lock itself down.** Arch's does not do so by itself, and Nvidia's driver, which is loaded unsigned, could
  not be used if it did.
- **The device's own key is as safe as the data partition.** Only root can read it there. But that partition opens by itself unless
  a passphrase or a start code was set, so somebody with the disk in their hands can read the key, and can then sign anything for
  this one PC. It is only trusted where somebody has added packages and confirmed it. Keeping it in the PC's security chip (TPM) would mend that.
- A version made here takes the kernel from the tested start file on the disk, and its signature is not checked again before the device signs it.
- The shim also starts what Debian signed, and whatever else the owner has confirmed.
- Kernel options from files that we did not sign are ignored, such as those from "Advanced" in the installer.
- The code of four digits is not a password to keep. It only shows that whoever asked is the one at the keyboard, for one start.
- This shim also switches off old, unsafe versions of GRUB and of itself, for every system on the PC. A Linux next to ours that has missed those
  repairs for years could stop starting. Read in Debian's packaging, not tried.

Install sticks still need Secure Boot off: what their menu tells the kernel is ignored when it is on, and they
would start as if they were an installed device. So `tools/stick.sh` takes the shim off them.

## Before a release

1. **A real key.** Whoever has it can start anything on every device that trusts it, and it cannot be taken back from them.
   So it should not be in GitHub's secrets, but in hardware that signs and never gives it away. Not decided yet.
   `build.sh` has the one place where the keys are named.
2. The installer calls `secure-start` and shows the code.
3. `crumpet-os.json` says `"secure_boot": true`, and the texts that say "switch it off" change.
4. Try it on real PCs.

A shim of our own, with our key built in, needs no blue screen. It takes [the public review](https://github.com/rhboot/shim-review), a kernel that locks
itself down, signed drivers, and an organisation that Microsoft has checked. What is here stays as it is then: only the shim is another file.

## Trying it

`CRUMPET_SECURE_BOOT=all tools/vm.py start IMAGE` has firmware as on a new PC. `uefi11` and `uefi23` know only one of Microsoft's keys.

| Test | What it does |
|---|---|
| `tools/test-secure-start.sh`, in seconds | What `secure-start` answers and writes, also when the power goes in the middle. The firmware is a stand-in |
| `secure` of `tools/test-updates.sh`, on an image | Presses a person's keys: confirms our key from the disk, updates, refuses a version that nobody signed, confirms the device's key by its code, adds a package |

No test on an image covers yet: firmware with only one of Microsoft's keys, a newer start menu, switching Secure Boot on later, and erasing. The
first was tried by hand with a small Linux in QEMU.
