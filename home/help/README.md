# Crumpet Help

Plain answers on the TV for someone who is stuck, with a remote and without internet. An answer can
lead straight to the page of the settings it speaks of, and Back returns to the answer. "Crumpet
Help" is a working name.

![The questions](../pictures/help.jpg)
![One answer](../pictures/help-answer.jpg)

It is on the home screen and in the quick menu, which opens over any app when Home is held.

- Few words and one step at a time. "More detail" has the commands and files, for who wants them.
- Without internet, or with the sound off, what helps against that comes first, under "Right now".
- "I want to ask a person" shows what a helper will ask about: the version, the device, its memory. It
  is only shown. **Nothing is sent anywhere**, and there is no search and no question whether an answer
  helped.
- A child sees only the answers meant for children and is never led to the settings. The home screen
  refuses that itself, and so it does while it asks "Who is watching?".
- It is read aloud where [that is switched on](../../docs/READING-ALOUD.md).
- In Plasma Bigscreen it opens too, says that it is about Crumpet's own home screen, and leads nowhere.

## How the answers stay true

They are in `answers/`, one file for each topic, in English:

| Field | What it is |
|---|---|
| `id`, `ask` | A name for us, and the question as a person would say it |
| `say`, `do`, `then`, `deeper` | What it is about, the steps, what else to know, and what "More detail" shows |
| `open` or `app` | The page of the settings, or the app, that the button leads to. An app of ours has to be the first that the steps name in `{}` |
| `child` | Children see it too |
| `now` | It comes first when this is so: `offline` or `silent` |
| `shows` | `device`: with what a helper will ask about |
| `rests` | **What makes it true:** files, and words that have to be in them |

`make.py` puts them together at each build of the TV edition, and refuses when

- something that an answer rests on is gone from its file,
- `{Where it plays}`, the name of a button, is neither on the page that the answer leads to nor in what it
  rests on, or a page, an app or a command does not exist,
- a page of the settings has no answer that leads to it,
- a language lacks a text, or a translation changed a name or a command.

It says which answer to read again. Then change the answer, or if it is still true, only what it rests
on. Names in `{}` are filled in from the texts of the home screen, so an answer always calls a button
what the screen calls it, in each language.

It can not tell whether an answer is any good, or notice something new that nobody wrote about, save for a
new page of the settings. A comment or a document does not count as a reason, as either can be wrong
itself.

**Adding one:** write it into the file of its topic, name in `rests` the lines of code that do what it
says, run `python3 home/help/make.py`, and add what it finds missing to `words/`.

## How it is made

A small program of its own beside the home screen, with Qt under the LGPL and the colours, letters and
lists in `../ui`. It asks the home screen over D-Bus (`../src/door.h`) which pages there are, whether a
grown-up has the remote, and to open one. Any program of the person can ask that, so the home screen opens
only what it shows them anyway, and nothing while a PIN is typed.

We looked at the help programs of [GNOME](https://github.com/GNOME/yelp) (GPL-2.0-or-later) and
[KDE](https://docs.kde.org/stable5/en/khelpcenter/khelpcenter/credits.html) (GPL). Both show manuals and are
made for a mouse, so rule 3 of [APPS.md](../../docs/APPS.md) applies.

## Not there yet

- Tried without a graphics card in KWin, with a remote's keys. Not on a real TV.
- The translations were made by Claude and not read by native speakers.
- Only the TV has it. The answers are about the TV's own home screen.
- Hebrew, Persian and other languages without a translation get English.
