# The on-screen keyboard for a phone

`crumpet-keyboard` types into any app by touch. KWin starts it, says which text field has the
focus and what it is for, and shows it at the bottom of the screen, above anything there that
keeps its own room. The app is made smaller, so that its text field stays in sight.

## What it does

| Do this | And this happens |
|---|---|
| Hold a letter | Its accents, and the numbers in the top row: slide to one and let go |
| Tap shift twice, or hold it while typing | Only capitals |
| Two spaces after a word | A full stop. The next sentence gets its capital |
| Hold delete | Goes on deleting, faster and faster |
| Slide on the space bar | Moves the cursor |
| The globe | The next language, if more than one was chosen |
| The face | Emoji. Swipe sideways for the next page, hold one that comes in colours of skin, **abc** for the letters |
| The key pointing down | Puts the keyboard away. Tap the text to have it back |

Number, phone, PIN, email and web address fields get keys for them. Password fields get no
capitals and show no large letter over the key. Nothing that is typed is stored, logged or learned, but for one thing:
the last 32 emoji, for the page with the clock. They are in `keyboard.conf` below (`emoji=`) and leave the phone
for nowhere. Fields for passwords, addresses and numbers have no emoji key.

## Making it yours

The keyboard has the language of the phone, if there is a file for it, and English.
`~/.config/crumpet-phone/keyboard.conf` can say which ones instead:

```ini
[General]
languages=en, fr
```

A language is a plain file. Copy one from `/usr/share/crumpet-phone/keyboard/layouts` to
`~/.local/share/crumpet-phone/keyboard/layouts` and change it, or give it a new name and add that
to `languages`. `en.keys` says how to write one. A file that can't be read is left out, and the log
says why. Changes are there after signing in again.

The emoji are those of Unicode's own list, `emoji-test.txt` from the package `unicode-emoji`, in its order. One's own copy goes to
`~/.local/share/crumpet-phone/keyboard/emoji-test.txt`.

## How the session starts it

In `kwinrc`, with the whole path:

```ini
[Wayland]
InputMethod=/usr/share/applications/io.github.oncrumpet.keyboard.desktop
```

## How it is made

`src/layout`, `emoji`, `typing` and `board` decide everything and know no screen: the tests use them alone.
`src/panel` speaks to KWin, `src/keyboard` joins the two, and `ui/` is only the picture.

What KWin and the apps do that decided some of it:

- KWin only shows the keyboard after a touch, not after a mouse click or a key. It does not hide it
  when the focus goes: the program does.
- The part of the window that takes touches counts as the keyboard. What pops up is above that.
- Keys and text go different ways through an app. In Qt a text overtakes a key sent before it, so
  a full stop takes back the space with `delete_surrounding_text` and not with the delete key.
- An app that asks for the keyboard again only repeats what it said. With `text-input-v3` (GTK)
  every change in the app looks like that.
- Qt has no public way to make a panel, but leaves a window alone that has
  `Qt::BypassWindowManagerHint` when `QT_WAYLAND_USE_BYPASSWINDOWMANAGERHINT` is set. `winId()` is
  then its Wayland surface. So there is no private Qt in here, but a new Qt should be tried first.

## Not there yet

- Tried in a virtual screen with pretend touches only, not on a phone.
- After it was put away in a GTK app, it can come back when the text is scrolled or changed.
- A full-screen window is not made smaller by KWin, so the keyboard lies over it.
- KWin does not pass on what Enter should do or that a web page wants `inputmode=numeric`.
- Emoji cannot be searched, and a couple or a family only comes in one colour of skin for everybody.
- No suggestions, no vibration or sound, and nothing yet for Hindi, Chinese, Japanese and
  Korean: the last three need more than keys. Nobody who writes them has tried the keys for German,
  Spanish, Italian, Portuguese, Russian and Arabic.
