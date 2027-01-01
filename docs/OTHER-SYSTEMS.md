# Starting Windows or another system from here

Crumpet OS can restart into another system that is on the device, without the firmware's own menu and its key.

| Edition | Where |
|---|---|
| TV | Hold Home for the quick menu. "Restart into Windows" is below "Restart" and wants a second press. With more than one other system it is "Restart into another system" |
| Desk | "Restart into another system" among the apps, also found by typing "Windows" |
| Phone | Not there: our phones have no such list |
| Terminal | `crumpet-os-switch list`, then `crumpet-os-switch to ID` |

It is for one time only. The start after it is as usual.

## How

The firmware of a PC keeps a list of systems, and everything that installs itself adds an entry. `/usr/lib/crumpet-os/other-systems`
reads it, leaves out ourselves, other tools, USB sticks, and what is on a disk that is not there, and tells the firmware which
one comes next (`BootNext`). Then the device restarts.

| Why not | |
|---|---|
| Our own start menu (systemd-boot) | It only knows what is on the same start partition, so not Windows on a second disk. And started through another program, Windows with BitLocker [can ask for its recovery key](https://bugzilla.redhat.com/show_bug.cgi?id=2049849), as the security chip notices that program. The firmware starts it itself |
| Making the other one first in the list | The device would stay there, and nobody could come back without the firmware's menu |

Whoever is at the device may do it, without the PIN: nothing here is changed, and the firmware's menu lets them do the same.
The home screen does not offer it while a child has the TV, because the child's limits end where another system starts.

If the system was deleted and only its entry is left, it says so and does not restart. If the restart is refused, the
choice is taken back.

## What it does not do

- **It finds only what the firmware lists.** After the firmware was reset or updated, an entry can be missing. The system
  is then not offered, although it is there.
- **A restart inside Windows**, as its updates do, comes back here if Crumpet OS is first in the firmware's list. If Windows put
  itself first, a restart leads to Windows again, and coming back takes the device's start menu.
- Another Linux that uses the same start partition and the same program there (`\EFI\systemd`) cannot be told from us.
- Old PCs without UEFI, and most ARM boards, have no such list.
- **The clock can be wrong after Windows**, which usually sets the device's clock to local time. It is right again once there is
  internet.
- Some firmwares may ignore the choice. Then Crumpet OS starts again.

## Trying it

`tools/test-other-systems.py` has made-up lists and takes a moment. The test `switch` of `tools/test-updates.sh` restarts a virtual
TV with real UEFI firmware, where a second copy of the start menu stands in for Windows. Not tried: a real Windows, BitLocker,
and real devices.
