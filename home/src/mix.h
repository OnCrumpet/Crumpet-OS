// Which layers of the home screen's music are heard, and how loud, from one moment to the next. It
// touches no file and no sound card, so the tests can go through it note by note. music.cpp plays
// what this says.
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
};

class Mix
{
public:
    static constexpr int rate = 48000; // Opus knows no other.
    enum Layer { Bass, Guitar, Vibraphone, Harp, Brushes, Kalimba, Ambience, AmbienceAlone, BellsOnBeats, BellsBetween, BellsHigh, Layers };
    /// The names of their files.
    static constexpr std::array<const char *, Layers> names{"bass", "guitar", "vibraphone", "harp", "brushes", "kalimba", "ambience", "ambience-alone", "pulse-beats", "pulse-offbeats", "pulse-high"};
    /// In the last two the players are gone, and only the ambience stays.
    enum Scene { Home, Settings, Child, Alone, Typing, Left };
    enum Chime { None, Finished, Failed };

    explicit Mix(Beats beats) : m_beats(std::move(beats)) { settle(false); }

    /// Where the device is now. `percent` is how far something is that someone watches being
    /// installed, or -1. `heard` is whether the music is: if not, changes need not wait for a beat.
    void moment(Scene scene, int percent, bool heard);
    /// What was watched is over. The bells stop on a beat, and the chime answers one beat later.
    void over(bool well);

    /// Nothing is heard any more. What was still to come does not wait for the next time.
    void rest() { settle(false); }

    /// Where in the loop the next sample is.
    qint64 place() const { return m_now % m_beats.length; }
    /// Whether any of the next `frames` samples of a layer can be heard.
    bool sounds(Layer layer, int frames) const;
    /// How loud a layer is, `ahead` samples from now.
    float gain(Layer layer, int ahead) const;
    /// Which chime starts within the next `frames` samples, and how many samples from now.
    Chime chime(int frames, int *ahead) const;
    void advance(int frames);

private:
    /// A slow change: it stays at `from` until `start`, and is at `to` after `takes` samples.
    struct Move { float from = 0, to = 0; qint64 start = 0, takes = 1; };
    qint64 next(qint64 from, bool bar = false) const;
    float at(const Move &move, qint64 when) const;
    void go(Layer layer, float to, qint64 start, double seconds);
    void settle(bool heard);
    float wanted(Layer layer) const;
    Beats m_beats;
    std::array<Move, Layers> m_moves;
    Scene m_scene = Home;
    int m_percent = -1;
    Chime m_chime = None;
    qint64 m_chimeAt = 0;
    qint64 m_now = 0;
};
