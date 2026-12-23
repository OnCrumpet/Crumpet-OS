# Firmware

Most Wi-Fi, Bluetooth, graphics and sound chips need a file from their maker before they work.
The kernel hands it to them. These files are closed: nobody but the maker can read or change them.
They are the exception to Crumpet OS being open source.

An image holds what Intel and AMD PCs need, as Arch packages it, unchanged, and with each licence
in `/usr/share/licenses`. The list is in `mkosi.conf`.

| Package | For | Its terms for passing it on |
|---|---|---|
| `linux-firmware-amdgpu`, `-radeon` | AMD graphics | Unchanged, with the licence. US export rules apply |
| `linux-firmware-intel` | Intel graphics, Wi-Fi, Bluetooth, sound, cameras | Unchanged, with the licence. A few sensor files are from Dell, HP and Lenovo. Dell asks whoever breaks its terms to cover its costs |
| `linux-firmware-realtek`, `-mediatek` | Wi-Fi, Bluetooth, network | With the licence. Realtek's also unchanged |
| `linux-firmware-atheros` | Qualcomm Wi-Fi and Bluetooth | Unchanged, with the licence, for Qualcomm chips only. **Qualcomm may end the permission at any time, without a reason** |
| `linux-firmware-broadcom` | Broadcom Wi-Fi, Bluetooth, network | Unchanged, with the licence, for Broadcom chips only. Names countries it may not go to |
| `linux-firmware-cirrus`, `-ti` | Laptop speakers | Unchanged, with the licence, for the maker's own chips only |
| `linux-firmware-nvidia` | Nvidia graphics from before 2018 | Unchanged, with the licence, and only for "operating systems distributed under the terms of an OSI-approved open source license". **See below** |
| `sof-firmware` | Laptop sound on Intel and AMD | Open source (BSD and ISC) |
| `amd-ucode`, `intel-ucode` | Fixes for the processor itself | Unchanged, with the licence |
| `wireless-regdb` | Which Wi-Fi channels each country allows | Open source |

## Nvidia

Cards from 2018 on (GeForce GTX 16 and RTX, "Turing" and newer) use Nvidia's own driver:
`nvidia-open`, the part in the kernel, which is open source, and `nvidia-utils`, which is not and
brings the firmware. Nvidia lets it be passed on "for use with operating system kernels distributed
under the terms of an OSI-approved open source license", unchanged and with its licence. Linux is
such a kernel.

Nvidia [ended support for older cards](https://archlinux.org/news/nvidia-590-driver-drops-pascal-support-main-packages-switch-to-open-kernel-modules/)
in that driver. They get the kernel's own driver, nouveau, through
`/usr/lib/crumpet-os/older-nvidia`. It is slower, and no such card has been tried.

Tried on an RTX 2080 Ti passed through to a virtual machine: the TV edition, Crumpet Browser and
Crumpet Market draw on the card. With Nvidia's driver switched off, nouveau took over and the
desktop started.

The licence of the firmware for older cards says "operating systems" where the driver's says
"kernels". Whether an image that also holds closed files counts is a question for a lawyer. Arch
ships the same files. Without them older cards have no 3D. They are 1 MB; the files for newer
cards, 100 MB, are left out because Nvidia's own driver doesn't use them.

## Left out

- **`linux-firmware-other`.** Mostly old or rare devices, among them files that the kernel's own
  list calls "Allegedly GPLv2+, but no source visible".
- **`linux-firmware-amd`** (servers, and extras for some laptops), and the packages for servers,
  switches and phones that Arch lists as optional.

## Where this comes from

The licence texts in the Arch packages of 20 December 2026, and
[WHENCE](https://gitlab.com/kernel-firmware/linux-firmware/-/blob/main/WHENCE), the kernel's list
of every file and its terms. This is a reading of those texts, not legal advice.
