# Screens the phone edition is tried on

The checks of the phone edition change the screen of the running virtual phone to the shapes below.
In each they look whether every window fits, and take a picture. The pictures are what shows a
crowded or cut-off page, so look at them in the run's results when you change something people see.

| Shape | Pixels, scale | Phones |
|---|---|---|
| 360 x 780 | 1080 x 2340, 3 | Galaxy A17, A27, A56, S26 |
| 360 x 800 | 720 x 1600, 2 | Galaxy A07, and many inexpensive phones |
| 384 x 832 | 1152 x 2496, 3 | Galaxy S26 Ultra |
| 390 x 844 | 1168 x 2525, 2.99 | iPhone 17e, and iPhones from 12 to 14 |
| 402 x 874 | 1200 x 2607, 2.98 | iPhone 17, 17 Pro, 18 Pro |
| 414 x 896 | 824 x 1784, 1.99 | iPhone 11, XR |
| 440 x 956 | 1320 x 2868, 3 | iPhone 17 Pro Max, 18 Pro Max |

The shape is the size as apps see it: pixels divided by the scale. KWin rounds the width in pixels
of a screen made this way down to a multiple of 8, so the scale of some was changed a little to get
the right shape.

## Why these

They are the shapes of the best-selling phones of 2026, and those with a large share of web visits
worldwide and in Canada, where Crumpet OS is made:

- Best sellers: [third quarter](https://smartanalyticsglobal.com/global-top-selling-smartphone-families-q3-2026/),
  [second quarter](https://www.androidheadlines.com/2026/08/apple-and-samsung-owned-every-spot-in-the-q2-2026-best-selling-smartphone-list.html).
- Shares of screens in September 2026: [worldwide](https://gs.statcounter.com/screen-resolution-stats/mobile/worldwide),
  [Canada](https://gs.statcounter.com/screen-resolution-stats/mobile/canada).
- Sizes: [iPhones](https://useyourloaf.com/blog/iphone-17-screen-sizes/).

Which shape the Galaxy A56, S26 and S26 Ultra and the older iPhones have is our own knowledge, not
read in those lists. 393 x 852 is common too, but only 3 points wider than one above.

Not imitated: rounded corners, and how a phone feels or how fast it is. Holes for cameras are not part of these
checks either, see below.

## Holes for cameras

On many phones the camera looks through the screen. Nobody should have to read or touch anything there, so Crumpet's
own interface keeps clear of it:

- **Upright,** the bar at the top grows until the hole is inside it. What is new stands left of the hole.
- **On its side,** a black strip covers that edge, and apps end beside it.
- **The page for emergency calls** begins below it while the phone is upright.

Linux does not say where such a hole is, so each phone needs a file with its measures. **There is none yet.** No
measures were found that could be relied on, and a wrong one would take away part of a good screen. Plasma Mobile does
not know these files, and the lock screen and the keyboard do not ask for them.

The form is that of [gmobile](https://gitlab.gnome.org/World/Phosh/gmobile), which Phosh uses, so one file can serve
both. Measures are pixels of the upright screen, and the outline is written as in SVG:

```json
{ "name": "Made up", "x-res": 1080, "y-res": 2340,
  "cutouts": [{ "name": "front-camera", "path": "M 495 75 a 45 45 0 1 0 90 0 a 45 45 0 1 0 -90 0 Z" }] }
```

| To | Put it in |
|---|---|
| Try one | any file, and start `crumpet-phone --screen FILE` |
| Keep one for your own phone | `~/.config/crumpet-phone/screen.json`, and sign in again |
| Give one to everybody | `/usr/share/crumpet-phone/screens/NAME.json`. NAME is one of those in `/sys/firmware/devicetree/base/compatible` |

`--as-shipped`, which leaves out a person's own pages, leaves out their file too. A file is left out if it is larger than
64 KB, if its hole reaches further in than an eighth of the height, and on a screen of another shape, such
as a monitor. A phone that is upside down keeps no room.

Tried on 2 January 2027 with a made-up hole: in pictures of a pretend phone, and through a display driver in a virtual
machine whose finished picture was looked at as the glass would show it. The strip was at the camera's edge, whichever
way the phone was turned. Not on a real phone.

## Using them in a check

In a file in `tools/checks/phone/` whose name comes after `many-screens.sh`, with something open:

```bash
in_shapes my-page                              # all of them
in_shapes my-page 360x780=1080x2340@3          # one, as written at the top of many-screens.sh
```

Each shape takes about ten seconds. Without KVM, as in the check of the ARM edition, it does nothing.
