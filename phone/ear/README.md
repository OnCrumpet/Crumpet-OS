# The screen at the ear

During a call the screen goes off when the phone is held to the ear, so that the cheek presses nothing, and comes back
when it is taken away. `crumpet-ear` does it, in Crumpet's own interface and in Plasma Mobile. It has no window.

| What happens | What the screen does |
|---|---|
| The phone comes near during a call, or is near as it starts | Off |
| It is taken away | On |
| The loudspeaker is switched on | On, and a hand over it changes nothing |
| The other side hangs up | Stays off until the phone is taken away. In a pocket it stays off, and after 30 seconds the sensor rests |
| The power button is pressed at the ear | On, and it stays so until the phone was away once |
| Another call comes in during this one | Stays off at the ear |
| The sensor stops answering | On |
| A call only rings | Nothing. Whoever takes it looks at the screen |

If the program itself stopped, the power button still lights the screen.

## How it is made

`src/ear` decides, and knows no sensor, modem or screen: `tests/ear.cpp` uses it alone. `src/main.cpp` tells it what
ModemManager says of the calls, callaudiod of the loudspeaker, and
[iio-sensor-proxy](https://gitlab.freedesktop.org/hadess/iio-sensor-proxy) of the sensor. That is only asked during
calls, as it costs power. KWin does the switching, and ignores touches while the screen is off.

## What only a real phone can show

Every image build makes a call with a pretend modem and a stand-in for the sensor (`tools/checks/phone/ear.sh`). Not seen:

- Whether the phone's kernel has its sensor and iio-sensor-proxy finds it, and how near "near" is.
- How fast it is. A screen that goes off late is touched by the cheek.
- Headphones: with them in, the sensor still counts.
