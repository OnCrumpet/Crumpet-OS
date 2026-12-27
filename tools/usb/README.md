# The USB drawer

Pretend USB devices for a virtual machine: controllers, headsets, a webcam, sticks, a phone, and some that are
broken. They can be plugged in, used and pulled out while the machine runs.

```sh
tools/usb/drawer.py list                          # what there is, and the buttons each has
CRUMPET_QEMU=$(tools/usb/drawer.py $PWD/vm qemu | xargs) tools/vm.py start out/IMAGE.raw
tools/usb/drawer.py vm open &
tools/usb/drawer.py vm plug ps5
tools/usb/drawer.py vm press ps5 down down cross
tools/usb/drawer.py vm did headset played         # waits until something was heard in the headset
tools/usb/drawer.py vm unplug ps5                 # as someone would, without telling the machine first
```

The checks of an image do the same with `usb plug ps5` ([checks/tv/usb.sh](../checks/tv/usb.sh)).

## How it works

QEMU can hand a USB port to another program (`usb-redir`, on Arch in the package `qemu-hw-usb-redirect`).
Here that program is the drawer. What the machine asks a device at that port arrives here, and what is answered goes
back. So nothing of it is inside the machine: the kernel finds a device, picks the driver, udev gives out the rights,
and our apps see what they would see with a real one. The image is the one that people get.

| File | What is in it |
|---|---|
| `drawer.py` | The command, and the list of all devices |
| `wire.py` | The cable to QEMU, and what every device has in common |
| `pads.py`, `hid.py` | Controllers; keyboards, mice, remotes with a stick, a security key |
| `sound.py` | Headset, speakers, microphone, hi-fi converter |
| `disks.py` | Sticks, disks, a card reader; a phone and a camera |
| `others.py` | Webcam, printer, piano, network, Bluetooth, and the broken ones |

A new device is a class in one of these, and a line in `DEVICES`. Its numbers and answers have to be those that the
driver in Linux looks for. Devices of no particular maker have the number 1209, which is for free projects.

## What it cannot show

- **Real quirks.** Each device was written from what Linux's drivers ask and expect, not recorded from a real one.
  A real one may answer later, in another order, or with something nobody wrote down.
- **The sound card of a PlayStation 4 controller**, the paddles of the dearer controllers, and signing in with the security key.
- **Power and cables:** too little current, a bad hub, a cable that only charges, a port that does not wake up.
- **Radio.** The Bluetooth stick finds nobody, and the stick of a controller never loses its controller.
- **Chips with a language of their own:** most Wi-Fi sticks, the common network adapters of Realtek and ASIX, TV
  tuners, and capture cards.
- **How it feels:** delay, rumbling, how something sounds.

So a few real controllers, a headset and a webcam still have to be tried by hand before a release.
