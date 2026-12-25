"""The two chimes that end an update, low and warm. The pair is meant for all of Crumpet, so that "done" and "not this time"
sound the same everywhere. They were written for Crumpet Market, for soft vibraphone, a marimba for the low note, and a quiet synthesised
swell under the chord. This is their score, and how it is played."""
# (player, note, thousandths of a second from the start, dB)
CHIMES = {
    # The home chord, climbed: its fifth, its root, its third, then all of it.
    "finished": [("vibraphone", "F#3", 0, -3), ("vibraphone", "B3", 150, -2), ("vibraphone", "D#4", 300, -1),
                 ("marimba", "B2", 470, -4), ("vibraphone", "B3", 470, -3), ("vibraphone", "D#4", 478, -3), ("vibraphone", "F#4", 485, 0),
                 ("swell", "B3", 470, -13), ("swell", "D#4", 470, -14), ("swell", "F#4", 470, -14)],
    # Two chords, E and then home. Nothing falls hard: no harm was done.
    "failed": [("marimba", "E3", 0, -4), ("vibraphone", "B3", 0, -3), ("vibraphone", "E4", 8, -2), ("vibraphone", "G#4", 16, -1),
               ("swell", "E4", 0, -14), ("swell", "G#4", 0, -15),
               ("marimba", "B2", 760, -3), ("vibraphone", "B3", 760, -3), ("vibraphone", "D#4", 768, -2), ("vibraphone", "F#4", 776, 0),
               ("swell", "B3", 760, -13), ("swell", "D#4", 760, -14), ("swell", "F#4", 760, -14)]}
FADE_IN = {"vibraphone": .012, "marimba": .022, "swell": .4}       # seconds: a soft mallet, not a strike
DARKER = 2400                                                      # Hz: above this it gets quieter quickly
ROOM = dict(seconds=1.1, db=-15)
LOUD = -29.4                                                       # LUFS over the loudest .4 seconds: 1 dB over the loud places of the music
