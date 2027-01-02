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

To change how it looks, copy the whole package to
`~/.local/share/plasma/shells/io.github.oncrumpet.phone` and edit it there.

## How a PIN is checked

`crumpet-os-protect` keeps the PIN of the lock screen, checks it, and counts the wrong ones, all as
root. The image's `/etc/pam.d/kde` asks it, through `check-pin` in `../session`. If nobody chose a PIN,
`no-pin` there lets a swipe open the lock. On another system KDE's usual file asks for the password.

## Locking

Call `Lock` on `org.freedesktop.ScreenSaver`, path `/ScreenSaver`, on the session bus. It answers
when the screen is covered. Call it once: a second call in the first moments stops the lock screen
as it starts. It comes back, but after four such stops only an error text is left.

`GetActive` and the signal `ActiveChanged` there tell whether it is locked. After a change to
`~/.config/kscreenlockerrc`, call `configure` on `org.kde.screensaver` at the same path.
For a password with letters in it, `letters=true` under `[Greeter][LnF][General]` in that file
opens the field for letters at once, and lets one change between it and the digits.

## Emergency calls

`Emergency.qml` is the button under the keys. It starts the page in [`../emergency`](../emergency/README.md), which
lies over the lock screen. Plasma Mobile's lock screen loads the same file: `../session/emergency-in-plasma` puts it there.

## Its words

`words/` has a file for each language. QML may not read files from the disk, so the build makes one
script of them, `Texts.js`. `Say.qml` picks the language from `/etc/locale.conf`, as the locker may have
been started before another one was chosen, and shows the time and date as the home screen does.
A new text is written `Say.it("...")`.

## Not there yet

- Tried in a container only, with software graphics: on no phone, and not with Arch's packages.
- Fingerprints: the locker can take them, but it only starts to look once someone swipes or taps.
- Notifications.
- Only the page with the clock was looked at in other languages, not the one with the PIN.
