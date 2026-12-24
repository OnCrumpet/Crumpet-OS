# Children's profiles

For the TV, in [Crumpet's own home screen](../home/README.md). Plasma Bigscreen knows nothing of
them, so nothing holds a child there.

![Who is watching?](../home/pictures/who.jpg)

## For grown-ups

1. Settings > Children > Add a child. The first time, you choose the PIN that also guards the system.
2. Give the child a name and a picture, then the apps they may open, and the limits.
3. Press the two heads at the top of the home screen and give the remote away.

| | |
|---|---|
| Apps | None until you choose some. New apps are never added by themselves. Crumpet Market is not offered, as it adds and removes apps, nor is the page that lets phones in as remotes |
| Time each day | Counts while the child has the device, also at the home screen. It does not count while the device sleeps, the TV is off or the screen went dark |
| Not before, not after | The hours of the day. Midnight at either end is no limit |
| Days off | Saturday and Sunday, or what is usual in your country. They have limits of their own |
| More time | With the PIN: from the page that says the time is over, or in Settings. It is for today only, and also counts after the evening hour |
| Ask who is watching | When the device or the TV is turned on after a grown-up had it. After a child had it, it is still that child's |
| Changing between children | Free, unless you ask for the PIN there |

A child is told when ten, five and one minutes are left. Then the home screen comes back and what
plays is paused. The app stays open, so nothing in it is lost, and it is there again when there is
more time.

What somebody else had open is closed when a child gets the device, so a child never lands in a
grown-up's film. What the child had open stays, also while a grown-up uses the device in between.

![The page that says the time is over](../home/pictures/time-up.jpg)

If you forget the PIN, the device has to be erased.

## What it does not do

- **It holds a child, not a program.** Every app runs as the same user as the home screen, and an
  app made for it could change the home screen's files or start another. Do not give a child a
  terminal or a file manager.
- It does not look at what is shown inside an app. Crumpet Browser opens any website, unless the
  parental lock in its own settings is on.
- Apps are signed in to the same accounts for everybody on the device, and an app may offer again
  what was open in it last, as Crumpet Browser does with its tabs.
- An app that goes on without a window, or that asks whether to save, is not ended when a child
  gets the device. Its window stays out of the child's reach.
- Whoever can take the disk out, or start another system from USB, gets past it.
- Going back to an older version of the system, from the menu when it starts, can lead to one that
  knows nothing of children. That needs a keyboard.
- Whoever watches a grown-up enter the PIN with the arrows can read it.
- A clock that is set wrong moves "not before" and "not after". Setting it back gives no new day.
- It counts for this device only.

## How it works

`/usr/lib/crumpet-os/family` keeps the profiles and counts the time. It runs as root and starts
with the first question on `/run/crumpet-os-family`, which only the signed-in user can open. Without
children it ends again after a minute. The home screen shows what it says, and closes the windows of
apps that a child may not open. It also ends KRunner, which a keyboard opens with Alt+F2 and which
starts any program.

| In `/var/lib/crumpet-os/family/` | |
|---|---|
| `children.json` | Names, pictures, apps, limits, and the choices for all of them |
| `today.json` | Who has the device, and what was used and given today |

Nothing leaves the device. There is no history: what was used is forgotten the next day.

The PIN is not kept here. The service hands it to `/usr/lib/crumpet-os/protect check`, which counts
wrong ones. While there are children it leaves a line in `/var/lib/crumpet-os/protection/needed-by/`,
so that the PIN cannot be turned off under them.

If the service does not answer, nobody gets a home screen before it does, and an app that is open
stays as it is.

### Questions

One line of JSON for each connection, and one line back.

| `do` | With | Needs the PIN |
|---|---|---|
| `status` | `away`: nobody was there since the last question | |
| `unlock` | `pin`. For three minutes, what needs the PIN is allowed | |
| `lock` | | |
| `be` | `who`: a child, `"grown"`, or `null` for nobody yet | For `"grown"`, and for leaving a child if `ask_to_swap` is on |
| `more` | `who`, `minutes`: 0 takes back what was given | Yes |
| `save` | `child`: without an `id` it is a new one | Yes |
| `remove` | `who` | Yes |
| `set` | `ask_first`, `ask_to_swap`, `days_off` (1 is Monday) | Yes |

A grown-up who has the device needs no PIN for these. Every answer is the whole state: `who`,
`children` with `left` in seconds (`null` without a limit) and `why` it is over, and `error` with a
sentence when something was refused.

`crumpet-os-family status` shows the same in a terminal.
