# Reading the screen aloud

For people who cannot see the screen, or cannot read what is on it.

| Edition | In the first setup | After it |
|---|---|---|
| TV | A voice of our own | The same voice, on Crumpet's own home screen, in its settings, in the quick menu and in Crumpet Help |
| Desk | The same | Plasma's screen reader Orca, also in apps |
| Phone | Nothing yet | Nothing yet. An interface that is only touched needs gestures for it |

## Turning it on

- **In the first setup:** press Back three times on the first page, or Escape on a keyboard. Apple's TV
  uses [the same three presses](https://support.apple.com/en-qa/guide/tv/atvb73e46488/tvos). The page
  after it has a switch as well.
- **By being told:** when nobody has pressed anything on the first page for 20 seconds, a voice says so,
  once in each language. The page then says that any button silences it. That press does nothing else,
  and the voice does not speak up by itself again, not after a restart either.
- **Later:** Settings > Picture on the TV. On the desk Plasma's settings, or Meta+Alt+S.

On a TV that uses Plasma Bigscreen this chooses Crumpet's own home screen, as Bigscreen would be silent. Apps on the
TV have to read themselves aloud, and few do.

## How it works

`home/ui/Reader.qml` looks at what the remote is on. Whatever can be chosen says in `spoken` what is to
be read, and the page around it in `spokenTitle`. Of a new place only what changed is read, and a press
cuts off what is being said. Something new that can be chosen needs its own `spoken`.

Notes wait until nothing else is said, and until a PIN was typed. One that a press cut off is said again.

**A PIN or password** is never read. After each press only "3 typed" is said. But whoever chooses the
digits with the arrows has to hear which one they are on, and so does everyone else in the room. The
number keys of a remote or a keyboard avoid that: nothing but the count is said.

## The voice

`home/src/aloud.cpp` starts [espeak-ng](https://github.com/espeak-ng/espeak-ng), a program of its own
under GPL-3.0-or-later, and hands it the text. It needs no network, and adds 8 MB to a release. Orca and what
it needs adds 28 MB to the desk edition. That includes brltty, the driver for braille displays, which Orca
requires. It starts by itself only when a braille display that it knows is plugged in.

It sounds like a machine, and is not equally good in all languages. We let a speech recogniser
(Whisper, "small") write down ten sentences of the setup. The share of letters it got wrong, for this
voice and for a natural one ([Piper](https://github.com/OHF-Voice/piper1-gpl)):

| | en | de | es | it | pt | fr | ru | hi | ar | ko | zh | ja |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| espeak-ng | 3% | 7% | 10% | 15% | 15% | 28% | 40% | 69% | 81% | 86% | over 100% | over 100% |
| Piper | 0% | 2% | 1% | 6% | 2% | 2% | 9% | | 8% | | 16% | 8% |

A person used to this voice may understand more than the recogniser, and nobody who speaks these
languages has listened yet. In Japanese it says "Chinese letter" for every kanji, so it is not offered
there.

A natural voice is about 60 MB for each language. Twelve of them do not fit in a release, whose files
GitHub limits to 2 GB. They are to become a download that a person can choose.
