# Emergency calls

The lock screen has a button for them, also without a PIN. It opens a page over the lock screen with the numbers
for the place, keys to type another one, and "Call". Nothing else can be reached from it, and the phone stays locked.
It works in Crumpet's own interface and in Plasma Mobile.

**It was only tried with a pretend modem.** What a real phone and network do is not known, see below. Nobody should
rely on Crumpet OS for help in an emergency yet.

## Two parts

| Part | What it does |
|---|---|
| `/usr/lib/crumpet-os/emergency-call` | Knows the numbers, asks ModemManager for the call and follows it. No window, no session and no Qt needed |
| `crumpet-emergency` | The page. It starts the other one and shows what it says |

```
emergency-call numbers       the numbers for here, the best known first
emergency-call may NUMBER    0 if it is one for emergencies, 1 if not
emergency-call call NUMBER   calls, and says "dialing N", "ringing N", "active N", then "ended" or "failed WHY".
                             "unconfirmed" comes before "ended" if the call may still go on
emergency-call tone KEY      a key that the other side hears
emergency-call state         one of those lines for a call that is going on, or "none"
emergency-call hang-up       ends it. 1 if the modem would not, 2 if ModemManager does not answer, else 0
```

`call` ends with 0 after a call, 2 if the number is not one for emergencies, and 3 if there was none:
`failed no-modem` or `failed refused`.

## Which numbers

- Those of the country that the network is in, and of the phone's own country if no network is in reach. They come
  from Google's [libphonenumber](https://github.com/google/libphonenumber), which the telephone uses anyway.
  Countries are found by the network's number in `mobile-broadband-provider-info`.
- Those that the SIM card names.
- Always 112 and 911, which the GSM standard has every phone know. Without a SIM card also 000, 08, 110, 118, 119
  and 999.

Any other number is refused, or a locked phone could call anybody.

## What it does to get through

- A number that helps in some country, while no network says which country this is: 112 is called.
- A modem that was switched off, as in flight mode, is switched on first.
- Without a network of its own, or without a usable SIM card, ModemManager only lets some numbers out. Then it calls 112,
  which phones may send over any network, and the page says so.
- If a number is refused, or the call ends before it rings, it tries 112. If there is more than one modem, it tries each.
- Another call is ended first. A second wish for help joins the call that is there.
- It asks logind to keep the phone awake and NetworkManager to leave flight mode, but waits for neither to start. Before the
  phone's own files are unlocked they can't.
- If the modem refuses to hang up, ModemManager forgets the call all the same: `state` says "none" and `call` says "ended",
  though the line may still be open. Only the 1 of `hang-up` tells, or "unconfirmed" if it was `call` that hung up. Then
  the page says so, and a later 0 does not take it back: a second `hang-up` finds no call any more. After a 2, a `call` that
  runs goes on trying and has the last word.
- While ModemManager does not answer, the call counts as going on, and a wish to hang up is repeated until it does. If it
  hangs for good, `call` does not end either. After more than 20 seconds of quiet it can say
  "unconfirmed" although the modem did end the call.
- The call belongs to ModemManager. If the page or this program stops, it goes on, and opening the page shows it again.

The numbers at the top only fill in the number. The call is a second touch elsewhere, because pockets touch too.

## Trying it

`tools/test-emergency.sh PROGRAM` runs the real ModemManager with `tools/modem.py`, a pretend modem, in a container.
It checks that this modem is the only one before each call. Every image build does the same from the locked
phone by touch (`tools/checks/phone/emergency.sh`). The number they call is 555012, which only the pretend SIM card
calls one for emergencies. **Never use a real one for a test on a device with a modem.**

The page alone, with a program of your own in place of the one that calls:
`crumpet-emergency --with ./my-script`.

## What only a real phone can show

- Whether the modem and the network treat it as an emergency call at all: ahead of others, over any network, and to the
  right place. That is the modem's own work, and ModemManager has no word for "this one is for emergencies".
- Sound, and the loudspeaker.
- Calls over 4G (VoLTE). Where the older networks are gone, a phone without it may reach nobody.
- Whether a modem takes one without a SIM card.

Not there: sending where you are (AML), calling by pressing the power button several times, and medical details
on the lock screen.
