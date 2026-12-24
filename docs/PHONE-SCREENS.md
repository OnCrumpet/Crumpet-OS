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

Not imitated: rounded corners, notches, holes for cameras, and how a phone feels or how fast it is.

## Using them in a check

In a file in `tools/checks/phone/` whose name comes after `many-screens.sh`, with something open:

```bash
in_shapes my-page                              # all of them
in_shapes my-page 360x780=1080x2340@3          # one, as written at the top of many-screens.sh
```

Each shape takes about ten seconds. Without KVM, as in the check of the ARM edition, it does nothing.
