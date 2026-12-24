# The lock screen of Crumpet's phone interface

KDE's own screen locker, unchanged, does the locking: it covers every window, keeps touches and
keys from the apps, and asks the system (PAM) whether a PIN is right. What it shows comes from
here. No file here can open the phone: only a yes from the system does.

If a file here does not load, the locker shows KDE's plain lock screen instead. That one needs the
package `plasma-workspace`. Without it there is nothing to fall back to and the phone stays locked.

| Folder | What is in it | Goes to |
|---|---|---|
| `contents/lockscreen/` | What is on the screen. `Look.qml` has the colours, `Ask.qml` talks with the system | `/usr/share/plasma/shells/io.github.oncrumpet.phone` |
| `xdg/` | That this package is the one to show, and when to lock | `/usr/share/crumpet-phone/xdg`, which only our session has in `XDG_CONFIG_DIRS` |
| `pam/kde` | How a PIN is checked: five wrong ones, then five minutes | `/usr/share/crumpet-phone/pam.d`. The image copies it to `/etc/pam.d/kde` |

To change how it looks, copy the whole package to
`~/.local/share/plasma/shells/io.github.oncrumpet.phone` and edit it there.

## What the image has to do

- **Give the account a password, or an empty one** (`passwd -d`). An account made without either is
  closed: no PIN is right, and the phone locks as it starts.
- Make the file that counts wrong PINs, with a line in `tmpfiles.d`:
  `f /run/faillock/NAME 0600 NAME NAME`. The locker does not run as root and cannot make it. Without
  it nothing is counted, and a PIN can be tried without end.

## Locking

Call `Lock` on `org.freedesktop.ScreenSaver`, path `/ScreenSaver`, on the session bus. It answers
when the screen is covered. Call it once: a second call in the first moments stops the lock screen
as it starts. It comes back, but after four such stops only an error text is left.

`GetActive` and the signal `ActiveChanged` there tell whether it is locked. After a change to
`~/.config/kscreenlockerrc`, call `configure` on `org.kde.screensaver` at the same path.
For a password with letters in it, `letters=true` under `[Greeter][LnF][General]` in that file
opens the field for letters at once.

## Not there yet

- Tried in a container only, with software graphics: on no phone, and not with Arch's packages.
- Fingerprints: the locker can take them, but it only starts to look once someone swipes or taps.
- Emergency calls, and notifications.
- Only in English.
