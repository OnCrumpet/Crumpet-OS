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
| `sof-firmware` | Laptop sound on Intel and AMD | Open source (BSD and ISC) |
| `amd-ucode`, `intel-ucode` | Fixes for the processor itself | Unchanged, with the licence |
| `wireless-regdb` | Which Wi-Fi channels each country allows | Open source |

## Left out

- **`linux-firmware-nvidia`.** Nvidia lets it be passed on only "for use on operating systems
  distributed under the terms of an OSI-approved open source license". Whether an image that also
  holds closed firmware counts is a question for a lawyer. Without it, most Nvidia
  cards should show a picture but have no 3D, which has not been tried. It would add about 100 MB.
- **`linux-firmware-other`.** Mostly old or rare devices, among them files that the kernel's own
  list calls "Allegedly GPLv2+, but no source visible".
- **`linux-firmware-amd`** (servers, and extras for some laptops), and the packages for servers,
  switches and phones that Arch lists as optional.

## Where this comes from

The licence texts in the Arch packages of 20 December 2026, and
[WHENCE](https://gitlab.com/kernel-firmware/linux-firmware/-/blob/main/WHENCE), the kernel's list
of every file and its terms. This is a reading of those texts, not legal advice.
