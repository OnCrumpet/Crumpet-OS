# Turning with the device

Hold a phone, a tablet or a folded laptop on its side, and the screen and the apps turn along. A lock keeps the
screen as it is.

| | Turns by itself | The lock |
|---|---|---|
| Phone, Crumpet's own interface | Always | **Turning** in the panel from the top, and Settings > Screen |
| Phone, Plasma Mobile | As KDE made it | KDE's own, in its quick settings |
| Desk | Only while it is used as a tablet | The button beside the clock. Used as a laptop, it waits behind the arrow |
| TV | Never | Not needed |

To keep the screen **on its side**, turn the device first, then lock it. It goes back to upright, still locked, for example when the
device restarts, a laptop is unfolded, or a monitor is plugged in: KWin keeps no direction for the lock.

On a desk, System Settings > Display & Monitor chooses more: also turning while it is a laptop, or one direction by hand.

## How

- **KWin does it**, KDE's window system. It hears from `iio-sensor-proxy` how the device is held, and turns the
  built-in screen. To apps this is any other change of the screen's size, so they need nothing of ours.
- It turns only a built-in screen, and only where there is a sensor. That is why a TV stays upright. Without both, no switch is shown.
- `home/src/turning.*` is the lock, for phone and desk. It only tells KWin over Wayland whether to turn. Telling it the direction as well would
  keep that after a restart, but KWin then also takes it for the way the screen should stand without a sensor, and a laptop
  that was once locked as a tablet would stand on its side for good.
- `home/turned` is a small script in KWin. Apps draw nothing while the device is locked. When it was turned
  then, they kept their old shape after unlocking, and KWin remembered it (seen with KWin 6.8.4, in Qt's and GTK's apps). The script makes
  them fit once the lock screen is gone.

## What was tried

In a virtual machine with a pretend sensor, whose screen KWin was told is a built-in one, with pretend touches: all four
directions, the locks of the phone and the desk, a restart while locked, a tablet that becomes a laptop again, and turning while the screen was locked. In the phone's interface also the
home screen, the apps, the open apps, the panel, the keyboard and the lock screen on their side.

Every image build turns the screen of a phone and a desk by command, also while it is locked, and looks whether an app fits.

Not tried: any real phone, tablet or folding laptop, the lock screen's PIN on its side, and a sensor that is
built in another way round than KWin expects. Then the screen would turn the wrong way, and the device needs a line in systemd's `60-sensor.hwdb`.
