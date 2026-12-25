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

On the TV this chooses Crumpet's own home screen, because Plasma Bigscreen would be silent. Apps on the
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
| Piper | 0% | 3% | 3% | 6% | 6% | 1% | 5% | | 17% | | 19% | 10% |

A person used to this voice may understand more than the recogniser, and nobody who speaks these
languages has listened yet. In Japanese it says "Chinese letter" for every kanji, so it is not offered
there without the natural voice.

## Natural voices

On the TV, whoever has the screen read aloud can add a natural voice: in Settings > Picture, and in the
first setup as soon as there is internet. Nothing is fetched without a yes. In languages where the voice
built in is hard to understand, both places say so.

A voice is about 63 MB, and 89 MB for Japanese. Twelve of them do not fit in a release, whose files
GitHub limits to 2 GB. The voice comes from [Hugging Face](https://huggingface.co/rhasspy/piper-voices),
which sees the device's internet address as any website does. For Japanese and Chinese a list of words
comes from PyPI. `voice/voices` has the addresses and sums, and `voice/get` fetches, checks and puts them
in `~/.local/share/crumpet-voices`. If the internet goes, it goes on later. If the file is gone or
another one, or there is no room, it says so and leaves nothing behind. Turning the voice off erases it.
When a newer system lists another voice for the language, it fetches that one, and the older one goes on
until it is there.

The program is Piper 1.9.0 (GPL-3.0-or-later), made in `voice/` and used unchanged, as a program of its
own. Its own copies of espeak-ng and Open JTalk are part of it, so Arch's updates do not reach them:
`voice/sources` has to follow their repairs. With what it needs it adds 15 MB to the TV edition. It stays
running while it is used, and starts to speak about a tenth of a second after a press on a desktop
processor of 2018. If it stops, or takes more than 15 seconds for one piece, the voice built in says the
rest. If it had said nothing before, it is left alone for a minute. Signs between a long run of single letters are left out. A
long text is said in pieces of 200 letters, so that a press is never
kept waiting for long, and of one line no more than 1000 letters are said. It leaves out a sign that
stands alone, such as a key of the keyboard, so the voice built in says that. In Japanese it is given the
name of the sign instead.

Only voices whose recordings and training allow any use are in the list:

| Language | Voice | Licence |
|---|---|---|
| English | ljspeech | Public domain |
| German | thorsten | CC0 |
| Spanish | davefx | CC0 |
| French | [siwis](https://datashare.is.ed.ac.uk/handle/10283/2353) | CC BY 4.0, trained on from hifi_tts_92 |
| Italian | paola | CC0, trained on from hifi_tts_92 |
| Portuguese | cadu | CC0 |
| Russian | denis | CC0 |
| Arabic | [clartts](https://www.clartts.com/) | CC BY 4.0 |
| Japanese | kokoro | CC0. Its list of words is BSD |
| Chinese | chaowen | CC0, trained on from hifi_tts_92. Its list of signs is Apache 2.0 |

hifi_tts_92 is Cori Samuel's voice from [Hi-Fi TTS](https://www.openslr.org/109/) (CC BY 4.0). Each voice
brings its own description, `LICENCE`. Hindi and Korean have none: the recordings of those that exist may
not be used commercially, or not passed on freely. Piper's own
[list](https://github.com/OHF-Voice/piper1-gpl/blob/main/docs/COMMERCIAL_USE.md) says the same.

The desk edition does not have them yet, as Orca speaks through another program.
