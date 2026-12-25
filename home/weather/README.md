# Weather and clock

The weather, timers and alarms on the TV, with a remote. "Weather and clock" is a working name.

![The weather in a town](../pictures/weather.jpg)
![One day, by the hour](../pictures/weather-day.jpg)
![Timers](../pictures/weather-timers.jpg)

The weather in the pictures is made up.

## What it does

- **Weather:** now, by the hour for a day, and by the day for ten days. OK on a day shows its hours, with
  the wind and the rain. After about two days the source goes by six hours. Up to eight places.
- **Timers:** one press starts one, and several can run at once.
- **Alarms:** once, or on some days of the week.
- **What rings** is shown over whatever is open, with "End it" and "5 more minutes". A film goes on under
  it. It starts softly and ends by itself after ten minutes. In a child's profile it can be ended too. While
  the page for the PIN is open, the PIN has the remote's keys, and what rings gets them after it.
- **On the home screen**, beside the date, the weather of the first place. This is off until someone turns
  it on in the app's settings. With large letters, or a long date, it gives way.

![What rings, over the question who is watching](../pictures/weather-ringing.jpg)

A device that is off or asleep does not ring, and nor does one whose TV is off. What was missed is told
when the device is back. Up to a quarter of an hour late, it rings after all.

## What is sent, and to whom

The forecast comes from the [Norwegian Meteorological Institute](https://api.met.no/), which makes it for
the whole world, free and without an account.

- **Nothing is sent before a person chooses a place.** The device does not guess where it is.
- **The institute is told the position of each place**, rounded to two decimals, which is about a
  kilometre. It sees the device's internet address, and says that
  [both are kept in its logs](https://docs.api.met.no/doc/TermsOfService). It is told that Crumpet OS asks, as its
  terms demand, and nothing about the device or the person.
- **It is asked while the app is open**, on the phone only while it is in front, and with the weather on the home screen also while that is in
  front. Never again before the time it names itself, which is about once an hour or half an hour.
- **The names of towns are on the device.** What is typed to find one is sent to nobody.

## The source, and why this one

| | MET Norway | Open-Meteo |
|---|---|---|
| Free for | Everyone, also for trade | [Non-commercial use](https://open-meteo.com/en/terms), under 10,000 calls a day |
| Licence of the data | [CC BY 4.0](https://docs.api.met.no/doc/License) | CC BY 4.0 |
| Account or key | None | None |

Crumpet OS may one day come on devices that are sold, so the second is out. The institute's terms ask
for its name beside the forecast, for a request that says who asks, and for
[an agreement above 20 requests a second](https://docs.api.met.no/doc/TermsOfService), counted over all devices
together. They would rather have apps ask through a server of their maker, but
[allow direct requests for moderate traffic](https://docs.api.met.no/doc/FAQ). With many devices one of
the two is needed: an agreement, or a server of ours, which would also hide people's addresses from the
institute. `src/source.cpp` is the only place to change.

[Where the towns come from](places/README.md).

## How it is made

| Program | What it does |
|---|---|
| `crumpet-weather` | Everything on the screen |
| `crumpet-clock` | Keeps the timers and alarms, and rings, also while the app is closed. No window |

`crumpet-clock` starts when something asks for it on the session bus, as `io.github.oncrumpet.clock`. After
a restart `crumpet-clock-early.service` starts it, if there are timers or alarms. `src/keeper.h` lists what it can be
asked. The home screen shows what rings (`../ui/Ringing.qml`); under Plasma Bigscreen, which knows
nothing of it, the app opens instead. The sound is made of a few notes in `src/chime.cpp`.

| File | What is in it |
|---|---|
| `~/.config/crumpet-weather.conf` | The places and the units |
| `~/.local/share/crumpet-weather/bells.json` | Timers and alarms |
| `~/.cache/crumpet-weather/` | The last forecast of each place |

What rings is in `bells.json` too: after a power cut it rings again, or is told if that was more than a quarter
of an hour ago. With a full disk everything goes on until the device is switched off, and the app says so. An
alarm that a wrong clock jumps over when it is put right waits for its hour by the right one.

It links Qt, KDE's KConfig and PulseAudio's client library, all under the LGPL. `words/` has the texts in the
eleven languages besides English; a test fails when one is missing. `forecast.cpp`, `bells.cpp` and `towns.cpp`
need no network, screen or clock, and `tests/sky.cpp` tests them. `tests/clock.py` talks to `crumpet-clock`
as the home screen does, with `tests/stand-in.cpp` in place of the sound and the clock, and a weather service of its own. The desk has KDE's KClock and KWeather. The phone has KClock,
and a weather app of its own in `../../phone/weather`, made of the same `src/`.

## Not there yet

- It does not wake a sleeping device.
- The real weather service was not asked yet: the tests and the pictures have a stand-in.
- No warnings of storms or floods, and no rain radar.
- No clock for other places but the time beside their names.
- The translations were not read by people who speak the languages.
- No real TV was used to try it.
