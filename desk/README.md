# The desk's lock screen

The computer signs in by itself and its account has no password. So that people can lock the screen and
open it again, the lock screen has a password of its own, for whoever wants one. The first setup asks. Later it is
chosen, changed and switched off in System Settings > Security & Privacy > Lock Password.

| | Without a password | With one |
|---|---|---|
| The screen locks itself, or Meta+L | A button opens it | The password opens it |
| The computer starts, or somebody signs out | The desktop comes | It comes locked |
| Five wrong ones | | Everybody waits, 30 seconds and then twice as long each time, up to an hour |
| Forgotten | | The [repair screen](../repair/README.md) switches it off after an hour. Files stay |

**What it is for:** it keeps others out while nobody is at the computer. It does not protect the files of a
stolen one, as [the disk's key is no secret](../docs/ENCRYPTION.md), and whoever has the computer to themselves for an hour can
switch it off, which its owner then sees. It is not asked before the system is changed. That is
[another PIN](../docs/UPDATES.md#asking-for-a-pin).

## How

- `crumpet-os-protect lock-screen` keeps it, as it keeps a phone's PIN: as root, scrambled with scrypt, and with
  the count of wrong ones. Only on a desk may it have letters: 4 to 64 characters. An accent counts the same, whichever way a
  keyboard sends it, and spaces at the two ends are left out.
- KDE's own lock screen, unchanged, asks PAM. The image's `/etc/pam.d/kde` lets a button open it if nobody chose
  a password, and otherwise asks `check-password`. That one also says how long to wait, in the device's language.
- `/etc/xdg/kscreenlockerrc` locks every start. `/etc/xdg/plasma-workspace/env/crumpet-lock.sh` takes
  that back where there is no password. If it ever fails, a start is locked once too often, never too seldom.
- A computer or phone that was paired in KDE Connect may be able to open the lock from afar, without the password. That is
  KDE's plugin "LockDevice", which can be switched off for each device in KDE Connect's settings.
- **Going back to a version from before there was a password**, in the start menu or on the repair screen, opens the
  desktop without asking. That ends once the computer has had two updates.
- The lock is for people at the screen, not for programs that already run as the person. Those can open it through
  systemd, as on other Linux desktops, and keep the person waiting with wrong passwords or open connections.
  Where there is no password they can choose one: then the repair screen helps.
- "Switch User" is not offered, as there is only one.
- When the screen locks by itself is Plasma's own page, "Screen Locking". "Never require password" there
  opens the lock without this one.
- `ui/` is the page in System Settings, `words/` its texts by their English text, and those of the lock screen.
  A test fails when one is missing. Claude wrote the translations, and nobody who speaks these
  languages has read them yet.

## Trying it

`tests/` and `tools/test-protect.py` take seconds. Each image build locks the screen of the real thing, types a
wrong and the right password, and looks whether a restart comes back locked (`tools/checks/desk/lock.sh`).

## Not there yet

- Fingerprints.
- The on-screen keyboard of the lock screen was not tried.
- Plasma's page "Users" still offers to change the account's password, which does not work.
