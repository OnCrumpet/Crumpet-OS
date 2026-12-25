// Which layers of the home screen's music are heard, and how loud, from one moment to the next, and
// what is played in between: an opening, last bars for those who leave, and a harp that leads back
// in. It touches no file and no sound card, so the tests can go through it note by note. music.cpp
// plays what this says.
#pragma once
#include <QByteArray>
#include <QtGlobal>
#include <array>
#include <vector>

/// When the beats of the piece are, in samples from the start of the loop.
struct Beats {
    qint64 length = 0;
    int inBar = 4;
    std::vector<qint64> at;
    /// From beats.json. Without a length or beats it was not one.
    static Beats read(const QByteArray &json);
    bool good() const { return length > 0 && !at.empty(); }
    int bars() const { return int(at.size()) / inBar; }
};

/// What fits between two moments, for each bar of the piece: which ending, and which notes of the
/// harp. The places are in samples.
struct Changes {
    /// How long an ending has room, and how much of that is before its first beat. The opening has
    /// as much before it, and is as long as this.
    qint64 before = 0, each = 0;
    qint64 opening = 0;
    std::vector<int> ending;
    qint64 noteBefore = 0, noteEach = 0;
    int notes = 0;
    /// For each half beat of each bar, which note of the harp: on the way up to the tune, and the
    /// two that answer a key.
    std::vector<std::vector<int>> rise;
    std::vector<std::vector<std::array<int, 2>>> fall;
    /// From changes.json. One that does not fit to these beats has no endings.
    static Changes read(const QByteArray &json, const Beats &beats);
    bool good() const { return !ending.empty(); }
    /// How long the file of a sound has to be: Mix::Sound.
    qint64 needs(int sound) const;
};

/// How loud something is as time goes by: a few slow changes, one after the other.
class Line
{
public:
    float at(qint64 when) const;
    /// Where it goes in the end.
    float goal() const { return m_moves[size_t(m_count - 1)].to; }
    /// Whether any of it can be heard between these two.
    bool sounds(qint64 from, qint64 to) const;
    /// Forgets what was still to come, and is there at once.
    void set(float to);
    /// Leaves for there at `start` instead of what was still to come.
    void go(qint64 now, float to, qint64 start, qint64 takes, bool eased = true);
    /// And after that.
    void then(float to, qint64 start, qint64 takes, bool eased = false);

private:
    struct Move { float from = 0, to = 0; qint64 start = 0, takes = 1; bool eased = true; };
    std::array<Move, 5> m_moves;
    int m_count = 1;
};

class Mix
{
public:
    static constexpr int rate = 48000; // Opus knows no other.
    enum Layer { Bass, Guitar, Vibraphone, Harp, Brushes, Kalimba, Solo, Workshop, Ambience, AmbienceAlone, BellsOnBeats, BellsBetween, BellsHigh, Layers };
    /// The names of their files.
    static constexpr std::array<const char *, Layers> names{"bass", "guitar", "vibraphone", "harp", "brushes", "kalimba", "solo", "workshop", "ambience", "ambience-alone", "pulse-beats", "pulse-offbeats", "pulse-high"};
    /// What is played once, between two moments.
    enum Sound { Opening, EndTune, EndKalimba, EndGuitar, EndBass, EndBrushes, HarpNotes, Sounds };
    static constexpr std::array<const char *, Sounds> soundNames{"opening", "end-tune", "end-kalimba", "end-guitar", "end-bass", "end-brushes", "harp-notes"};
    /// In the last two the players are gone, and only the ambience stays.
    enum Scene { Home, Settings, Child, Alone, Typing, Left };
    enum Chime { None, Finished, Failed };
    /// Part of a file that is played once. Another one has another number.
    struct Once {
        int number;
        Sound sound;
        /// Where it begins in its file, when it is heard, and how long.
        qint64 from, start, length;
        Line loud;
    };

    Mix(Beats beats, Changes changes) : m_beats(std::move(beats)), m_changes(std::move(changes)) { rest(); }

    /// The music starts, or goes on after a silence. Nobody comes in with everybody else.
    void begin(bool opening);
    /// Where the device is now. `percent` is how far something is that someone watches being
    /// installed, or -1.
    void moment(Scene scene, int percent);
    /// What was watched is over. The bells stop on a beat, and the chime answers one beat later.
    void over(bool well);
    /// Nothing is heard any more. What was still to come does not wait for the next time.
    void rest();

    /// Where in the loop the next sample is.
    qint64 place() const { return m_now % m_beats.length; }
    /// Whether any of the next `frames` samples of a layer can be heard.
    bool sounds(Layer layer, int frames) const;
    /// How loud a layer is, `ahead` samples from now.
    float gain(Layer layer, int ahead) const;
    /// What is played once, now or soon.
    const std::vector<Once> &once() const { return m_once; }
    /// The first sample of it within the next `frames`, and how many. None when it is not its turn.
    int part(const Once &one, int frames, int *ahead, qint64 *place) const;
    float gain(const Once &one, int ahead) const;
    /// How far the ambience is behind a wall, from 0 to 1.
    float behindWall(int ahead) const { return m_wall.at(m_now + ahead); }
    /// Which chime starts within the next `frames` samples, and how many samples from now.
    Chime chime(int frames, int *ahead) const;
    void advance(int frames);

private:
    float wanted(Layer layer) const;
    float room(Layer layer) const;
    bool heard(Layer layer) const { return m_layers[layer].at(m_now) > 0.02f; }
    qint64 next(qint64 from, bool bar = false) const;
    qint64 halfBeat(qint64 from, int *which) const;
    int barAt(qint64 when) const;
    void go(Layer layer, float to, qint64 start, double seconds);
    void cut(Layer layer, float to, qint64 bar);
    void enter(Layer layer, qint64 bar, bool oneByOne, bool samePlayer);
    void change();
    void follow();
    void bells();
    Once &play(Sound sound, qint64 from, qint64 start, qint64 length, float loud);
    void harp(int note, qint64 start, float loud);
    void hush(Once &one, qint64 when, double seconds);
    void leadIn(qint64 until);
    Once *opening();
    Beats m_beats;
    Changes m_changes;
    std::array<Line, Layers> m_layers, m_rooms;
    Line m_wall;
    std::vector<Once> m_once;
    int m_number = 0;
    qint64 m_first = -1; // Where the opening ends and the piece begins.
    Scene m_scene = Home;
    int m_percent = -1;
    bool m_quiet = true;
    Chime m_chime = None;
    qint64 m_chimeAt = 0;
    qint64 m_now = 0;
};
