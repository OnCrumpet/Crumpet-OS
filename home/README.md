# Crumpet's own home screen for the TV

What a TV starts into. It is still young. Plasma Bigscreen is there as well: Settings > Home screen
leads to it, and "Crumpet's own home screen" there leads back.

![The home screen](pictures/home.jpg)

## What it does

| Press | On the home screen | In an app |
|---|---|---|
| Arrows, OK | Move and open | The app's |
| Hold OK, or Menu | More choices for this app | The app's |
| Back | Return to the last app | The app's |
| Home | Go to the first app | Go to the home screen, the app stays open |
| Hold Home | Quick menu | Quick menu over the app, which goes on playing |
| Volume, mute | Work everywhere | Work everywhere |

![The quick menu over Crumpet Browser](pictures/quick-menu.jpg)

A game controller does the same, with its middle button as Home. The home screen then calls the keys
by what is printed on that controller: A and B, ✕ and ○, or + for more choices. On a Nintendo
controller A is OK, although it sits where others have B. With a remote or a keyboard the words
change back. A controller of an unknown maker gets a remote's words. Which controller was used last is kept, from the
first setup on, so the first look at the home screen names its buttons too, as soon as it is there. A note says when one was
plugged in, but not for those that Steam makes for its games. On a keyboard Home is the
Windows key, and with the space bar it opens the quick menu.

Some apps only know a mouse, drawing programs for example. In those the arrows move a pointer and OK is
its button. Two presses move it by about one card in a game, or up and down by two lines of a list, each turn back halves that, and a held
arrow goes on by itself. A press of OK clicks, and OK held down while the arrows move draws or drags. With one thumb, hold
OK until the TV says that the button stays down, move, and press OK to let go. It comes by itself in the
apps that `onlyKnowsMouse` in `src/decide.cpp` names, because apps don't say this about themselves. In those that
their entry puts among office, drawing, chat and other browsers it comes where neither a mouse nor a keyboard
is, because a keyboard's Enter would click. Where one is, a note tells once how to get it. The quick menu switches it on or off in any other, and that is kept for everyone on the TV. It is the left
button only: with the right one KWin would open a menu of its own.
Back goes to such an app as
Escape, and pressed again within six seconds it leads home. Other browsers and file managers keep Back.

Moving and pressing make small sounds, never over an app or while something plays. Settings > Sound
turns them off. They are soft vibraphone notes in the key of the music; [clicks/](clicks/README.md) says which.
Settings > Home screen has the colour of what stands out. The colours are in `ui/Look.qml`.
A picture of one's own can be behind the home screen: open a photo in Crumpet Photos, press OK and choose "Put on home screen". It is
darkened as much as the words on it need (`src/behind.h`). Photos writes a copy to `~/.local/share/crumpet-home/behind.jpg`, without the
place and date in the photo, so it stays when the stick is pulled out. One can also be moved there by hand (`mv`: while a file is still being copied, half of it would be shown). Children do not see it, and it
is not shown behind the settings or with high contrast. The same page takes it away.

**A small second picture.** In the quick menu, "Small picture in a corner" makes an app that is open small,
over whatever is opened next: a camera or a stream during a film or a game. The remote stays with the large
one. The quick menu lets the small one be heard too, moves it to another corner, changes places with the
large one and closes it. The radio and Cast cannot be small. It is silent at first, only one is small at a time, and it is gone when somebody else is asked for. On the home screen it moves up beside the app's name, where it covers no tile, beside a question or a menu it is no wider than there is room, and it is smaller still at the upper edge over the settings and the keyboard. Crumpet Browser has one window for all websites. A newer one keeps the small website in a corner of that window when another one opens, and is made small again when somebody goes somewhere else; the quick menu leads to what can be done with that one, which the browser does itself. With an older one the TV asks before a website opened from the home screen or the settings takes the window from the small one, and one opened from another app, such as Crumpet Market, Files or Help, takes it without a question. `src/corner.h` has how it is made.

Only one app plays at a time, but for that small picture: when another begins, the home screen pauses the one before. Both have to tell
the system, as below.

**Messages.** What apps say is shown for a few seconds. Afterwards a bell with a number stands at the top of the home
screen. It leads to Settings > Messages, and so does the quick menu. OK on a message opens its app, or takes it away.
While a film plays nothing is laid over it. What came is said on the next visit to the home screen. Settings > Messages
can also show them at any time, or never. What an app marks as urgent is always shown.

![Messages](pictures/messages.jpg)

- A film is whatever plays in the app in front and tells the system so (MPRIS). Most players and browsers do. Most games
  and some apps do not, and messages are shown over those. Music in Listen is no film.
- Messages are kept in memory only, the last 50, and are gone when the device is turned off or restarted. They can hold
  private things, and everybody in the room uses the same screen. A child has no bell and no page for them.

**In the evening.** "Sleep timer" in the quick menu turns the device off after 15 to 120 minutes. In the last one it
asks over whatever plays, with "30 more minutes" first. Then what plays is paused and the device sleeps, or turns off
where it cannot sleep; the TV goes along if [that is switched on](#the-tvs-own-remote). If something rings meanwhile, it
waits until seven minutes after. "Softer loud sounds" holds back explosions and adverts: [how](night/README.md).

**The magnifier** in Settings > Picture enlarges part of the screen, up to four times and in every app. KWin does that
around its pointer, and `ui/Magnified.qml` leads the pointer to what the remote is on. An app does not say where
it is in there, so "Look around with the arrows" in the quick menu moves the view until OK is pressed.
In apps that tell KWin where somebody types, the view goes along, and so it does with a mouse.

The quick menu shows what plays, in any app that tells the system (MPRIS): OK stops it or goes on,
left and right go to the one before and the next. Beside the time it has the batteries of controllers,
remotes and headphones that say how full they are.

An app that is open shows a picture of where one was in it, while the remote is on it, unless "Open now" is right below.
What goes on playing, such as the radio, is named at the top and leads to its app. "Open now" is the last row, so the others stay where they are.

After the system went back a version, or when an added package holds an update back, a line above the
apps says so until it was read. OK on it says more, and what can be done.

It has pages for Wi-Fi, Bluetooth, sound, resolution, the TV, language, country, keyboard, time zone
and updates, so a remote is enough for these.

"Get started" is a row with a few things to add to a new device. Each goes when it is there, and the
whole row in Settings > Home screen. The list is `starters` in `ui/HomePage.qml`. An app
is shown in Crumpet Market, and nothing is added without the person. It has its own picture where
Flatpak already keeps one on this device, and a drawing where not. Nothing is fetched for that.
"TV: films and series" opens Pluto TV's website, and shows only in the countries of `films` in `ui/OnTv.qml`: look at
https://pluto.tv/sitemap when you change that list. In the United States "Game shows, soaps" (`daytime`)
opens its page of those channels. In China, where YouTube does not open, there are channels of the national broadcaster's website instead (`inChina`), and a
TV in Chinese elsewhere searches YouTube (`inChinese`). YouTube's tile goes on with the video that was stopped before the browser was closed, which
Crumpet Browser writes down in its `tabs.json` from version 0.6.1 (`Apps::leftVideo`). "News on TV" opens one broadcaster's page
in YouTube for TVs, by country and in the language of the TV (`news` there): a broadcast's own address dies when a new one is started, the page's does not. What was taken off the row, or removed as an app, stays away until the row is switched on again. A removed website leaves the ready-made tile.

What somebody likes to watch stands before the apps in the first row (`liked`). The first setup asks for
it, and holding OK on such a tile in "Get started" puts it there too. They are not apps, so they are not moved and do not show that they are open: that shows on the browser or the radio.

The keyboard on the screen follows the chosen keyboard and language. Holding OK on a letter offers
the ones like it. Which letters there are is in `ui/letters.mjs`; Chinese words and signs come by their sound
from the lists in `chinese/` and from ICU (`signsFor` in `setup/src/choose.cpp`), and Japanese has kana only. A terminal is among the
system tools, which Settings > Home screen shows.

Settings > Picture has a voice that reads the screen aloud: [how it works](../docs/READING-ALOUD.md).

A game under the quick menu loses the keyboard, and most stop then by themselves. Films keep theirs and go on.

"Help" in the quick menu, and on the home screen, has [answers for who is stuck](help/README.md), and
leads to the settings they speak of.

A small script for KWin, `session/kwin-script`, makes the window of any app fill the screen and puts
its questions in the middle. It is only used while Crumpet's own home screen is.

"Size of words and pictures" also goes to apps, when they are opened from here: `QT_SCALE_FACTOR` for
those made with Qt, `GDK_DPI_SCALE` for GTK 3, and `CRUMPET_SIZE` (0.8 to 1.6, not set for 1) for
Crumpet's own. An app that gives its sizes as a share of the screen has to read `CRUMPET_SIZE` itself.

### Finding something

"Find something" at the top takes one sentence: "a cooking show", "play some jazz", "open the radio". Where the
TV has a microphone it can be said, as below. Otherwise it is typed with the remote, a keyboard or a phone; the
phone's own keyboard can also take it down by voice.

What the sentence means is worked out on the TV, by lists of words in [ask/](ask), one for each language,
and English beside it. The TV does at once what is plain, such as opening an app or a page of Settings by
its name. Otherwise it says where one could look:

| Where | What happens |
|---|---|
| An app, or a page of Settings | It opens. For timers and questions about the weather that is the weather app |
| The radio | It opens at the stations of that kind: news, jazz, classical and seven more. A station has to be chosen there |
| YouTube | Crumpet Browser opens YouTube's page for TVs at what it finds |
| The web | Crumpet Browser opens the search engine that is chosen in it |
| Crumpet Market | It looks for an app or a game with these words |

Nobody gets the words before a place was chosen, and the TV shows the very words that would go out.
"Play some jazz" opens the radio at once, which then asks its list of stations for that kind,
as it does when somebody opens it by hand; the sentence itself does not go out. Nothing of what was typed is kept by the home screen. A child's home screen has no such button.

**By voice.** A USB microphone, a webcam or a headset is enough. The first time the TV offers a download that
understands speech, 82 MB for a weak processor and 190 MB for others ([speech/models](speech/models)); later it
is in Settings > Privacy. The microphone is on only while the page says that the TV listens: from OK on "Find
something" until one second after the last word, at most eighteen seconds. Whatever plays is paused for it.
[whisper.cpp](https://github.com/ggml-org/whisper.cpp) turns the sound into words on the TV. The sound is kept in
memory for that moment, in no file, and goes to nobody. What was understood is treated like what is typed.
After the download the TV reads one second of a tone with it, which takes as long as a sentence. Where that takes
more than twenty seconds twice in a row, it says so, keeps the download and offers to try again the next time.
Where the program cannot run at all, the download is taken away again.

From the second letter on, the keyboard offers whole words in place of the digits. They come from `ask/likely/`, a list for each language with the
likeliest first, and from the names of the apps, never from what somebody typed before. Hindi, Japanese and Chinese have none for their own letters yet:
on their page of Latin letters they get the English ones.

A new way to say something is a line in `ask/`, and a sentence for it in [tests/sentences.txt](tests/sentences.txt),
which holds what readers of all twelve languages tried. The lists in `ask/`:

| List | What it holds |
|---|---|
| `start`, `end` | What an order begins or ends with. `unless` has the letters that must not follow: 放 is to play, 放松 to relax. At the `end` they are letters that must not stand before. `nouns` has words that make it a name: "Spiele **für** Kinder" are games, and no order to play |
| `around` | Two words with the name between them: "turn the radio on", 把电视打开. A third one says which order that is, where it is not the two together: "can we have the radio on" is "put on" |
| `thens` | What joins two orders: "open YouTube and play jazz" |
| `apps`, `places` | Other names for our own apps and for the pages of Settings: "my pictures", "wifi" |
| `about`, `changes` | Beginnings of words that a page or an app is about, and of what one does to it: "**connect** to **wifi**". Together they put it first if nothing else is said, or only one unknown word: "I **forgot** my **wifi** password". In "how to **fix** a broken phone **screen**" something is, so a search comes first |
| `orders` | What needs no such second word: "louder", "no sound". It comes first by the same rule: "Musik aus", and not "Musik aus den 80ern" |
| `fillers`, `media` | Words that count as nothing for that rule: "today", "very", "the TV". `media`, such as "videos", count as nothing only where a page or an app is meant |
| `mine` | Whose pictures, or from when: "photos of **my wedding**" are the ones here, and "photos of cats" are not |
| `titles` | Names that would be read as an order or as one of our apps: "Watch Dogs", "The Time Machine", "Google Maps". They stay whole. An app that is really called like that is still opened. These names are read before anything else, also inside a longer sentence, so a short one can swallow an order |
| `titlesAlone` | The same, but only when nothing beside the name is said, or only an order: 放轻松 is a song, and 放轻松的音乐 relaxing music |
| `stays` | After "I want" or "give me" these words make it a title: "I want **you** back". Not after `searches`: "find **Love** Actually" |
| `phones`, `shares` | "**Connect** my **phone**" and "show my **iPhone** on the TV" are for Cast. `shares` holds beginnings of words, whole ones below four letters |
| `fromPhone`, `recorded` | "Play a **recording from my phone**": the TV cannot reach in there, Cast can. For pictures it stands beside Photos. Only when nothing else is said: not "delete the photos from my phone" |
| `removes` | "**Delete** Netflix": Crumpet Market, where apps are removed too. Only beside a search with `mine`, "delete my history", and with a word of `off`: "apaga a luz" |
| `onWeb` | "Search **the internet for** flights": the web comes before YouTube |
| `off`, `offAtEnd` | "Off", "close": such a sentence never opens anything at once. `offAtEnd` only as the last word: German "aus" is also "from" |
| `weather`, `timers`, `channels`, `stations`, `live` | Words that offer the weather app, Live TV or the radio beside a search |
| `clock`, `sky` | "What time is it", "rain": the weather app comes first only when nothing else is said, as in "rain tomorrow". "What time is the match" is for the web |
| `fresh` | What can stand beside the news, the weather or a station: "**today's** news". And "is there a game on **tonight**" is about sport |
| `listens`, `sounds` | "Listen to the news" is the radio's, "put on the news" may be Live TV's. And "the sound of rain" is no question about the weather |
| `asks`, `how` | Words that make a sentence a question. After `how`, "the TV" is what it is about, and nobody wants Live TV: "how do I clean the TV" is for the web |
| `games`, `plays`, `toPlay` | Words that make a sentence one about games. `toPlay` only if no name stands beside it, or if it is said of oneself (`i`), or with one of the `gameNames`: German "spielen" is also what the TV does with music |
| `match` | "Put **the game** on" is about sport: a search, with Live TV beside it, and no games |
| `videos` | "The **video** of my wedding" may be among the pictures here |
| `game`, `anyGame` | What Crumpet Market looks for when nobody said which game: "free games for kids", also with a word of `mine`: "a game for my daughter" |
| `appWords`, `installs`, `gets` | "Chess **app**", "how do I **install** Netflix", "**get** Netflix": Crumpet Market gets the name alone |
| `anyApp` | What stands beside those when no app is named: "**update all** apps" opens Crumpet Market itself |
| `youtube`, `onYoutube`, `youtubeMusic`, `youtubeApps` | Names for these two, and "on YouTube", which only says where to look. "Kids" makes it YouTube Kids |
| `programs`, `articles`, `little` | "App", "the" and "for": they say nothing beside a name |
| `after` | What can follow an order and is no title: "play **me some** jazz" |
| `goTo` | 去, "go to": only before a name or an address, as 去年 is last year |
| `kinds`, `beside` | Kinds of radio stations, and words that say nothing beside them: "a jazz station" |
| `joins`, `joinsOrTitle`, `wishes`, `i` | What ties a name to a verb in Japanese, Korean and Hindi. `keeps`: words that only look as if it did, such as 노을 |

Chinese is written in simplified signs there. What people type in traditional ones is compared as if it were
simplified, by a table in `src/ask.cpp` that was made with ICU ("Traditional-Simplified") from the signs in
`ask/zh.json`: a new word there may need its signs added. The search gets the words as they were typed.

### Languages

The home screen speaks the twelve languages of the first setup, and Arabic from right to left.
Another one chosen in Settings shows at once. It is the device's, so apps follow when they are opened
again. `words/` has the texts, one file for each language, with those of `setup/words` beside them. A
test fails when a text is missing. A text in `qsTr()` that has no translation shows in English. The
translations were written by Claude, and nobody who speaks these languages has read them yet.

### Music

Soft music plays on the home screen and in its settings, and nowhere else. It ends when an app is
opened, when anything else makes a sound, when the sound is off or the TV is turned off, and when
nobody has touched the remote for ten minutes. It goes on where it was. It is in layers, and a few
moments change which of them are heard: the tune leaves in the settings, for example. Settings > Sound turns it
off and has a volume for it alone. [music/README.md](music/README.md) says where it is from, and
how to put your own in its place.

While it plays, the sound card is in use, so an update that comes by itself waits, as it does for a
film. Ten minutes later it can go on.

### The TV's own remote

HDMI can carry the keys of the TV's remote (CEC). Makers call it Anynet+, Bravia Sync, Simplink and
other names, and it often has to be turned on in the TV's settings. Those remotes seldom pass on a
Home key, so here:

| Press on the TV's remote | It is |
|---|---|
| Hold Back | Home. An app gets the first press of Back too |
| Blue | Quick menu |

The TV turns on and shows this device when it starts, and turns off with it, unless the TV is
showing something else. When the TV is turned off, what is playing pauses. Settings > TV and its
remote changes this, and can make the device sleep with the TV.

The device needs a part that speaks CEC. Many small boards and TV boxes have it, most PCs do not:
those need an adapter. The USB one from Pulse-Eight is started by itself.

### Bluetooth

![The Bluetooth page](pictures/bluetooth.jpg)

Settings > Bluetooth finds remotes, controllers, headphones and keyboards, and pairs them, with a
code where they ask for one. Only the device that was chosen there can pair. Turning Bluetooth off,
or forgetting the remote in use, asks first, since it can leave a TV without anything to steer it.

### The PIN of the system

![The page that asks for the PIN](pictures/pin.jpg)

If a PIN guards the system, this page asks for it: with the arrows and OK, or the number keys of a
remote. An app under it goes on playing and does not hear the keys. Back leaves everything as it
is, and so does two minutes without a key. polkit decides what needs the PIN and checks it. This
program only asks, in place of Plasma's window for passwords, which a remote cannot use.

### Children

![A child's home screen](pictures/child.jpg)

Settings > Children gives each child a home screen of their own: large pictures, only the apps you
chose, and as much time as you allow, with other limits on days off. When the time is over, the
app stays open behind the page that says so, and a grown-up can give more with the PIN. It needs
the PIN of the system, no account and no network. [docs/FAMILY.md](../docs/FAMILY.md) has how it
works and what it cannot do.

## Making it yours

How it looks and what a key does is in `ui/`, in plain files that the device reads when it
starts. Copy one from `/usr/share/crumpet-home/ui` to `~/.local/share/crumpet-home/ui`, change it,
and sign in again. `Look.qml` has all colours and sizes. If a changed file does not work, all of
the shipped ones are used and a message says so. After an update, a copied file stays as it was
copied: compare it when something looks wrong.

## How it is made

KWin, KDE's window manager, runs unchanged and draws every window. The home screen is an
ordinary program beside it, so an app that crashes does not take it along.

| Folder | What is in it |
|---|---|
| `src/` | What knows the device: apps, windows, keys, controllers, sound, network, the TV, Bluetooth. `decide.cpp` has what can be decided without any of them, and the tests |
| `ui/` | What is on the screen |
| `photos/` | [Crumpet Photos](photos/README.md): photos and home videos, a program of its own |
| `backup/` | [Backup](backup/README.md): a program of its own, on every edition |
| `help/` | [Crumpet Help](help/README.md): answers when someone is stuck, a program of its own. The build stops when one is no longer true |
| `radio/` | [Listen](radio/README.md): radio stations, podcasts, and one's own music |
| `weather/` | [Weather and clock](weather/README.md): the forecast, timers and alarms, and the program that rings |
| `files/` | [Crumpet Files](files/README.md): files on the device and in shared folders at home, a program of its own |
| `live/` | [Live TV](live/README.md): television from an aerial, with a USB tuner, a program of its own |
| `films/` | [Crumpet Films](films/README.md): films and series with their covers, a program of its own |
| `night/` | ["Softer loud sounds"](night/README.md): what evens out the sound |
| `words/` | The texts in other languages |
| `speech/` | What fetches the download that understands speech |
| `ask/` | The words that "Find something" understands, for each language |
| `music/` | What plays on the home screen |
| `session/` | What the TV signs in to, and choosing between this and Bigscreen |
| `family/` | The service of the system that keeps the children's profiles and counts their time |

It is written for Crumpet OS and holds no code from Plasma. The libraries it uses are Qt and KDE
Frameworks, under the LGPL. opusfile, which reads the music, is under the BSD licence.

If it stops by itself it is started again, the second time without the person's own files. After
four times in a short while, Bigscreen comes instead, but not while a child has the device. After the
next update, or going back a version, this one is tried again. Who chose Bigscreen keeps it.

Two things in KWin decided how it is built:

- An app must keep the keyboard while the quick menu is over it. Crumpet Browser, and others,
  stop playing when they lose it. So the menu never asks for the keyboard: it borrows the keys it
  needs as global shortcuts while it is open.
- KWin raises a full-screen window when anything else of the same program is used. So the home
  screen is a window without a frame that fills the screen, and not a full-screen one.

The pointer for the arrows borrows keys in the same way, and moves the pointer through KWin's
`org_kde_kwin_fake_input`, which KWin gives only to programs whose desktop file asks for it. It has
nothing to move at home, under the quick menu, on a PIN page, while something rings, and when a
child's time is over: the binding is in `ui/Main.qml`.

## Trying a change

On Arch, with the packages under `BuildPackages` and `Packages` in `mkosi.profiles/tv/mkosi.conf`
and `mkosi.conf.d/apps.conf` beside it:

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
build/crumpet-home --ui ui    # inside a Plasma or KWin session
```

KWin only tells an installed program about other windows, so "Open now" stays empty this way.

## Not there yet

- Hidden Wi-Fi networks, and those that need a name as well as a password, cannot be joined.
- Tried in virtual machines only: no real TV, remote, controller or graphics card. CEC and
  Bluetooth were tried with a simulated TV and simulated devices. The USB adapter was not tried.
- A keyboard that wants a code typed on it gets half a minute, which is Bluetooth's own limit.
- The names on controllers come from Linux's own drivers and were tried with simulated ones.
- While an app is being installed, the home screen does not show it yet.
- The pointer was tried with KolourPaint, a keyboard and a simulated controller. The other apps in its
  list are there because they are known to need a mouse.
- A sound output that sleeps can swallow the first small sound.
- Whoever watches the TV sees which digits are chosen with the arrows.
- The screen goes dark when nobody is there, but is not switched off.
- Speech was tried with recorded voices from a program, in English, German, French and Spanish, and a simulated
  microphone: no real voice, microphone, noisy room or weak processor. It is least good at short sentences in
  French. A microphone that starts with silence in a loud room may listen for the full eight seconds. The microphone in a remote mostly does not work on Linux, and no key of a remote starts it.
- "Find something" knows the names of apps, but not what is
  in them, such as films in Crumpet Films. A Claude wrote its words, and nobody who grew up with
  the languages has read them. YouTube's search page was tried in a
  test image with Crumpet Browser, not on a real TV.
- Nothing from inside apps is on the home screen.
- The magnifier does not follow the remote inside apps, Crumpet's own included. A message can lie outside of what is
  seen while the view follows somebody who types. A wide line, as in the settings, does not fit in the view, and its
  switch on the right is then not seen. It was tried without a graphics card.
- The sleep timer does not fade the sound out first.
- The small second picture: a child has none, since their time is counted by the app in front. An app that
  stops when it is not in front stops here too, unless it lets others start it again (MPRIS). A game that
  only draws for the whole screen shows a part of its picture, as SuperTux does. Whether a game stays as smooth
  under one was not measured.
- Children's profiles were tried in a session without a graphics card, with a remote's keys. What they
  do not do is in [docs/FAMILY.md](../docs/FAMILY.md).
- Grown-ups all share one home screen.
- Text fields in apps other than Crumpet's get no on-screen keyboard.
