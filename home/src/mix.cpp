#include "mix.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtMath>
#include <algorithm>

namespace {
constexpr float away = 0;
float loud(double decibels) { return float(qPow(10, decibels / 20)); }
bool isBell(Mix::Layer layer) { return layer >= Mix::BellsOnBeats; }
constexpr qint64 seconds(double many) { return qint64(many * Mix::rate); }
// From here on the bells are doubled an octave higher: it will not be long now.
constexpr int nearly = 65;
// How much of the ambience there is behind the players, in decibels: 7 dB less than the tune. By
// itself it is played as recorded.
constexpr double ambience = -1.7;
// The opening is written over the last bars of the piece, so that bar one follows by itself.
constexpr int openingBars = 8;
constexpr double openingRings = 2.3;
bool isEnding(Mix::Sound sound) { return sound >= Mix::EndTune && sound <= Mix::EndBrushes; }
/// Who is heard in something that is played once. It makes room for the bells as they do.
Mix::Layer who(Mix::Sound sound)
{
    switch (sound) {
    case Mix::EndTune: return Mix::Vibraphone;
    case Mix::EndKalimba: return Mix::Kalimba;
    case Mix::EndBass: return Mix::Bass;
    case Mix::EndBrushes: return Mix::Brushes;
    case Mix::HarpNotes: return Mix::Harp;
    default: return Mix::Guitar;
    }
}
}

Beats Beats::read(const QByteArray &json)
{
    const QJsonObject all = QJsonDocument::fromJson(json).object();
    Beats beats;
    beats.length = qRound64(all.value(u"seconds").toDouble() * Mix::rate);
    beats.inBar = qMax(1, all.value(u"beats_per_bar").toInt(4));
    for (const auto &beat : all.value(u"beats").toArray()) {
        const qint64 at = qRound64(beat.toDouble(-1) * Mix::rate);
        if (at < 0 || at >= beats.length || (!beats.at.empty() && at <= beats.at.back()))
            return {};
        beats.at.push_back(at);
    }
    return beats;
}

Changes Changes::read(const QByteArray &json, const Beats &beats)
{
    const QJsonObject all = QJsonDocument::fromJson(json).object();
    const auto samples = [&](const char *name) { return qRound64(all.value(QLatin1String(name)).toDouble() * Mix::rate); };
    Changes changes;
    changes.before = samples("before");
    changes.each = samples("each");
    changes.noteBefore = samples("note_before");
    changes.noteEach = samples("note_each");
    const QJsonArray keys = all.value(u"notes").toArray(), endings = all.value(u"ending").toArray(), up = all.value(u"rise").toArray(), down = all.value(u"fall").toArray();
    changes.notes = int(keys.size());
    const int bars = beats.good() ? beats.bars() : 0;
    if (bars < openingBars || changes.before < 0 || changes.each <= changes.before || changes.noteBefore < 0 || changes.noteEach <= changes.noteBefore
        || endings.size() != bars || up.size() != bars || down.size() != bars)
        return {};
    changes.opening = changes.before + beats.length - beats.at[size_t((bars - openingBars) * beats.inBar)] + beats.at.front() + seconds(openingRings);
    bool fits = true;
    const auto note = [&](const QJsonValue &key) {
        for (int i = 0; i < changes.notes; ++i)
            if (key.isDouble() && keys[i] == key)
                return i;
        fits = false;
        return 0;
    };
    const auto halves = qsizetype(beats.inBar) * 2;
    for (int bar = 0; bar < bars; ++bar) {
        const QJsonArray rise = up[bar].toArray(), fall = down[bar].toArray();
        const int ending = endings[bar].toInt(-1);
        if (ending < 0 || rise.size() != halves || fall.size() != halves)
            return {};
        changes.ending.push_back(ending);
        auto &rises = changes.rise.emplace_back();
        auto &falls = changes.fall.emplace_back();
        for (qsizetype i = 0; i < halves; ++i) {
            rises.push_back(note(rise[i]));
            const QJsonArray two = fall[i].toArray();
            falls.push_back({note(two.at(0)), note(two.at(1))});
        }
    }
    return fits ? changes : Changes();
}

qint64 Changes::needs(int sound) const
{
    if (sound == Mix::Opening)
        return opening;
    if (sound == Mix::HarpNotes)
        return notes * noteEach;
    return (1 + *std::max_element(ending.begin(), ending.end())) * each;
}

float Line::at(qint64 when) const
{
    int i = m_count - 1;
    while (i > 0 && when <= m_moves[size_t(i)].start)
        --i;
    const Move &move = m_moves[size_t(i)];
    if (when <= move.start)
        return move.from;
    if (when >= move.start + move.takes)
        return move.to;
    const double part = double(when - move.start) / double(move.takes);
    return float(move.from + (move.to - move.from) * (move.eased ? 0.5 - 0.5 * qCos(M_PI * part) : part));
}

bool Line::sounds(qint64 from, qint64 to) const
{
    if (at(from) > 0 || at(to) > 0)
        return true;
    return std::any_of(m_moves.begin(), m_moves.begin() + m_count, [&](const Move &move) {
        const qint64 end = move.start + move.takes;
        return end > from && end < to && move.to > 0;
    });
}

void Line::set(float to)
{
    m_count = 1;
    m_moves[0] = {to, to, 0, 1, true};
}

void Line::go(qint64 now, float to, qint64 start, qint64 takes, bool eased)
{
    const float from = at(now);
    m_count = 1;
    m_moves[0] = {from, to, qMax(start, now), qMax<qint64>(1, takes), eased};
}

void Line::then(float to, qint64 start, qint64 takes, bool eased)
{
    Q_ASSERT(size_t(m_count) < m_moves.size());
    const Move &last = m_moves[size_t(m_count - 1)];
    m_moves[size_t(m_count++)] = {last.to, to, qMax(start, last.start + last.takes), qMax<qint64>(1, takes), eased};
}

/// How loud a layer is in this moment. Each moment has a feeling of its own, all of them over the
/// same beat and the same chords. Moving, pressing and the quick menu change nothing.
float Mix::wanted(Layer layer) const
{
    if (isBell(layer)) {
        if (m_percent < 0 || m_chime != None || (layer == BellsHigh && m_percent < nearly))
            return away;
        return loud(layer == BellsHigh ? -1 : 0);
    }
    switch (m_scene) {
    case Home: // At home. Everybody plays.
        return layer <= Brushes ? 1 : layer == Ambience ? loud(ambience) : away;
    case Settings: // Curious: a machine that runs by itself, and somebody who turns its knob.
        return layer == Bass ? loud(-4) : layer == Workshop || layer == Ambience ? 1 : away;
    case Child: // Playful: a thumb piano shadows the tune, like a toy beside it.
        return layer == Guitar || layer == Vibraphone ? loud(-1) : layer <= Kalimba ? 1 : layer == Ambience ? loud(ambience) : away;
    case Alone: // Unwinding: one guitar by itself.
        return layer == Solo ? loud(-3) : layer == Harp ? 1 : layer == Ambience ? loud(ambience) : away;
    case Typing: // Nothing with a beat, for whoever looks for letters or thinks of a password.
        return layer == Ambience ? 1 : away;
    case Left: // Drifting off.
        return layer == Ambience || layer == AmbienceAlone ? 1 : away;
    }
    return away;
}

/// The others make room for the bells, until the chime is over.
float Mix::room(Layer layer) const
{
    if (m_percent < 0 || isBell(layer))
        return 1;
    return loud(layer == Harp ? -9 : layer == Vibraphone || layer == Kalimba ? -10 : layer == Workshop ? -6 : -4);
}

void Mix::rest()
{
    // Nobody misses a chime for something that ended while a film was on.
    if (m_chime != None)
        m_percent = -1;
    m_chime = None;
    m_quiet = true;
    m_first = -1;
    m_once.clear();
    m_wall.set(0);
    for (auto &line : m_layers)
        line.set(away);
}

void Mix::begin(bool opening)
{
    rest();
    m_quiet = false;
    m_wall.set(m_scene == Left ? 1 : 0);
    for (int i = 0; i < Layers; ++i)
        m_rooms[size_t(i)].set(room(Layer(i)));
    bells();
    if (!opening || m_percent >= 0 || (m_scene != Home && m_scene != Child)) {
        change();
        for (const auto layer : {Ambience, AmbienceAlone, Workshop}) // They need not wait for a bar.
            go(layer, wanted(layer), m_now, layer == Workshop ? 5.3 : 2.7);
        return;
    }
    const qint64 bar = m_beats.at[size_t((m_beats.bars() - openingBars) * m_beats.inBar)], here = m_now % m_beats.length;
    m_now += (bar - m_changes.before - here + m_beats.length) % m_beats.length;
    m_first = m_now + m_changes.before + m_beats.length - bar + m_beats.at.front();
    play(Opening, 0, m_now, m_changes.opening, 1);
    change();
}

void Mix::moment(Scene scene, int percent)
{
    // The chime of what is over comes first.
    if (m_chime != None)
        percent = m_percent;
    const bool moved = scene != m_scene;
    m_scene = scene;
    m_percent = percent;
    if (m_quiet)
        return;
    if (moved)
        change();
    follow();
}

/// The others step back for the bells, or forward again.
void Mix::follow()
{
    for (int i = 0; i < Layers; ++i)
        if (const float to = room(Layer(i)); to != m_rooms[size_t(i)].goal())
            m_rooms[size_t(i)].go(m_now, to, next(m_now), seconds(3));
    if (m_chime == None)
        bells();
}

void Mix::bells()
{
    for (const auto layer : {BellsOnBeats, BellsBetween, BellsHigh})
        if (const float to = wanted(layer); to != m_layers[layer].goal())
            go(layer, to, next(m_now), 4);
}

/// From one moment to another. Nobody is only turned down: who leaves plays two last bars, and who
/// comes back is led in by the harp, softly and one after the other.
void Mix::change()
{
    const qint64 length = m_beats.length / m_beats.bars(), half = length / (2 * m_beats.inBar);
    std::erase_if(m_once, [this](const Once &one) { return one.start >= m_now && one.sound != Opening; });
    Once *open = opening();
    if (open && (m_scene == Home || m_scene == Child)) {
        // It leads to both. Who plays then is only settled at its end.
        for (int i = Bass; i <= Solo; ++i)
            cut(Layer(i), wanted(Layer(i)), m_first);
        for (const auto layer : {Ambience, AmbienceAlone, Workshop})
            go(layer, wanted(layer), m_now, 5);
        return;
    }
    // Who gave way to an ending that begins right now is gone, even if a rest of it still sounds.
    const bool ending = std::any_of(m_once.begin(), m_once.end(), [this](const Once &one) { return isEnding(one.sound) && m_now - one.start < m_changes.before; });
    std::array<bool, Layers> here{}, leaves{}, comes{};
    for (int i = Bass; i <= Solo; ++i) {
        const auto layer = Layer(i);
        here[size_t(i)] = heard(layer) && !(ending && m_layers[size_t(i)].goal() == away);
        leaves[size_t(i)] = here[size_t(i)] && wanted(layer) == away;
        comes[size_t(i)] = !here[size_t(i)] && wanted(layer) > away;
    }
    // One guitarist: from the others' part to the one alone and back is no goodbye.
    const bool samePlayer = (leaves[Guitar] && comes[Solo]) || (leaves[Solo] && comes[Guitar]);
    if (samePlayer)
        leaves[Guitar] = leaves[Solo] = comes[Guitar] = comes[Solo] = false;
    const auto many = std::count(comes.begin(), comes.end(), true);
    const bool anyLeaves = std::count(leaves.begin(), leaves.end(), true) > 0;
    const bool toy = many == 1 && comes[Kalimba], oneByOne = comes[Guitar] || many > 2;
    qint64 bar = next(m_now + seconds(0.1), true);
    // The harp needs a few notes to lead anywhere.
    if (many && !toy && bar - halfBeat(m_now + seconds(0.03), nullptr) < half * 3 / 2)
        bar = next(bar, true);

    for (int i = Bass; i <= Solo; ++i) {
        const auto layer = Layer(i);
        Line &line = m_layers[size_t(i)];
        const float to = wanted(layer), now = line.at(m_now);
        if (samePlayer && (layer == Guitar || layer == Solo)) {
            if (to == away)
                cut(layer, away, bar);
            else
                enter(layer, bar, false, true);
        } else if (leaves[size_t(i)]) {
            cut(layer, away, bar);
            // The tune makes room for the harp, which answers at once.
            if ((layer == Vibraphone || layer == Kalimba) && bar - m_now > seconds(0.5)) {
                line.go(m_now, now * 0.6f, m_now, seconds(0.25), false);
                line.then(away, bar - seconds(0.09), seconds(0.075));
            }
        } else if (comes[size_t(i)]) {
            enter(layer, bar, oneByOne, false);
        } else if (!here[size_t(i)]) {
            line.go(m_now, away, m_now, seconds(0.05));
        } else if (to != line.goal()) {
            go(layer, to, bar, 3);
        }
    }
    // The ambience takes over while the last chord rings, and steps back once the players are there.
    const bool onlyLeave = anyLeaves && !many;
    go(Ambience, wanted(Ambience), bar, onlyLeave ? 5.3 : 2.7);
    go(AmbienceAlone, wanted(AmbienceAlone), onlyLeave ? bar + length : bar, 2.7);
    if (const float to = wanted(Workshop); to != m_layers[Workshop].goal())
        go(Workshop, to, bar, double(to > away ? 2 * length : length) / rate);
    if (const float wall = m_scene == Left ? 1 : 0; wall != m_wall.goal())
        m_wall.go(m_now, wall, m_now, seconds(wall > 0 ? 8 : 2.5));

    if (open) {
        hush(*open, bar - seconds(0.1), many ? 0.6 : 1.6);
        m_first = -1;
    }
    if (many) {
        for (Once &one : m_once)
            if (isEnding(one.sound))
                hush(one, bar - seconds(0.1), 0.6);
        if (!toy)
            leadIn(bar);
    } else if (anyLeaves) {
        int which = 0;
        const qint64 first = halfBeat(m_now + seconds(0.03), &which);
        const auto &two = m_changes.fall[size_t(which / (2 * m_beats.inBar))][size_t(which % (2 * m_beats.inBar))];
        for (int i = 0; i < 2; ++i)
            if (first + i * half < bar - seconds(0.05))
                harp(two[size_t(i)], first + i * half, i ? 0.7f : 0.9f);
    }
    if (!anyLeaves)
        return;
    const auto goodbye = [&](Sound sound) {
        const qint64 start = qMax(bar - m_changes.before, m_now), late = start - (bar - m_changes.before);
        Once &one = play(sound, m_changes.ending[size_t(barAt(bar))] * m_changes.each + late, start, m_changes.each - late, 1);
        // Where somebody plays on, the last note is gone when the chord changes.
        if (m_scene != Typing && m_scene != Left)
            hush(one, bar + 2 * length - seconds(0.1), 0.45);
    };
    if (leaves[Vibraphone])
        goodbye(EndTune);
    if (leaves[Kalimba])
        goodbye(EndKalimba);
    if (leaves[Guitar] || leaves[Solo])
        goodbye(EndGuitar);
    if (leaves[Bass])
        goodbye(EndBass);
    if (leaves[Brushes])
        goodbye(EndBrushes);
}

void Mix::over(bool well)
{
    if (m_quiet || m_percent < 0 || m_chime != None)
        return;
    const qint64 last = next(m_now + seconds(0.05)), then = next(last + 1);
    m_chime = well ? Finished : Failed;
    m_chimeAt = then;
    // The bell on the last beat rings, the one after it does not, and nothing is left of them when
    // the chime begins.
    constexpr double quick = 0.2;
    go(BellsBetween, away, (last + then) / 2 - seconds(quick + 0.015), quick);
    for (const auto layer : {BellsOnBeats, BellsHigh})
        go(layer, away, last + seconds(0.15), double(then - last) / rate - 0.21);
}

void Mix::go(Layer layer, float to, qint64 start, double takes)
{
    m_layers[layer].go(m_now, to, start, seconds(takes));
}

/// Within a few hundredths of a second, just before a bar: its first notes cover that.
void Mix::cut(Layer layer, float to, qint64 bar)
{
    const qint64 start = qMax(m_now + seconds(0.005), bar - seconds(0.09));
    m_layers[layer].go(m_now, to, start, qMax(seconds(0.01), bar - seconds(0.015) - start), false);
}

/// Well under its usual strength at first. The guitar grows the longest, as its first chord in a bar
/// is its strongest. After a silence the guitar comes first, then bass and brushes, then the tune.
void Mix::enter(Layer layer, qint64 bar, bool oneByOne, bool samePlayer)
{
    const qint64 length = m_beats.length / m_beats.bars();
    const int turn = !oneByOne || layer == Guitar || layer == Solo ? 0 : layer == Bass || layer == Brushes ? 1 : 2;
    const double less = samePlayer ? 5 : layer == Guitar ? 11 : 6;
    const qint64 from = bar + turn * length, takes = !samePlayer && layer == Guitar ? 3 * length : length * 3 / 2;
    const float to = wanted(layer);
    Line &line = m_layers[layer];
    line.go(m_now, away, m_now, seconds(0.02), false);
    line.then(to * loud(-less), from - seconds(0.09), seconds(0.075));
    line.then(to * loud(-less / 2), from, takes * 3 / 5);
    line.then(to, from + takes * 3 / 5, takes * 2 / 5);
}

Mix::Once &Mix::play(Sound sound, qint64 from, qint64 start, qint64 length, float loudness)
{
    Once one{++m_number, sound, from, start, length, {}};
    one.loud.set(loudness);
    return m_once.emplace_back(one);
}

void Mix::harp(int note, qint64 start, float loudness)
{
    play(HarpNotes, note * m_changes.noteEach, start - m_changes.noteBefore, m_changes.noteEach, loudness);
}

void Mix::hush(Once &one, qint64 when, double takes)
{
    when = qMax(when, m_now);
    one.loud.go(m_now, away, when, seconds(takes), false);
    one.length = qMin(one.length, when + seconds(takes) - one.start);
}

/// The harp climbs in half beats, from wherever the bar is now to where the tune begins.
void Mix::leadIn(qint64 until)
{
    int which = 0;
    for (qint64 at = halfBeat(m_now + seconds(0.03), &which); at < until - seconds(0.05); at = halfBeat(at + 1, &which))
        harp(m_changes.rise[size_t(which / (2 * m_beats.inBar))][size_t(which % (2 * m_beats.inBar))], at, 0.8f);
}

Mix::Once *Mix::opening()
{
    if (m_first <= m_now + seconds(0.1))
        return nullptr;
    const auto one = std::find_if(m_once.begin(), m_once.end(), [](const Once &any) { return any.sound == Opening; });
    return one == m_once.end() ? nullptr : &*one;
}

/// The next beat, or the first beat of a bar, at least a moment after `from`.
qint64 Mix::next(qint64 from, bool bar) const
{
    const qint64 loop = from - from % m_beats.length, in = from % m_beats.length;
    for (size_t i = 0; i < m_beats.at.size(); ++i)
        if (m_beats.at[i] > in && (!bar || i % size_t(m_beats.inBar) == 0))
            return loop + m_beats.at[i];
    return loop + m_beats.length + m_beats.at.front();
}

/// The next half beat, or this one, and which of the piece it is.
qint64 Mix::halfBeat(qint64 from, int *which) const
{
    const qint64 loop = from - from % m_beats.length, in = from % m_beats.length;
    const auto beat = [this](size_t i) { return i < m_beats.at.size() ? m_beats.at[i] : m_beats.length + m_beats.at.front(); };
    size_t i = 0;
    qint64 at = beat(0);
    while (at < in) {
        ++i;
        at = i % 2 ? (beat(i / 2) + beat(i / 2 + 1)) / 2 : beat(i / 2);
    }
    if (which)
        *which = int(i % (2 * m_beats.at.size()));
    return loop + at;
}

/// Which bar begins there.
int Mix::barAt(qint64 when) const
{
    const auto beat = std::upper_bound(m_beats.at.begin(), m_beats.at.end(), when % m_beats.length) - m_beats.at.begin();
    return beat == 0 ? m_beats.bars() - 1 : int(beat - 1) / m_beats.inBar;
}

float Mix::gain(Layer layer, int ahead) const
{
    return m_layers[layer].at(m_now + ahead) * m_rooms[layer].at(m_now + ahead);
}

float Mix::gain(const Once &one, int ahead) const
{
    return one.loud.at(m_now + ahead) * m_rooms[who(one.sound)].at(m_now + ahead);
}

int Mix::part(const Once &one, int frames, int *ahead, qint64 *place) const
{
    const qint64 from = qMax(one.start, m_now), to = qMin(one.start + one.length, m_now + frames);
    if (to <= from)
        return 0;
    *ahead = int(from - m_now);
    *place = one.from + from - one.start;
    return int(to - from);
}

bool Mix::sounds(Layer layer, int frames) const
{
    return m_layers[layer].sounds(m_now, m_now + frames);
}

Mix::Chime Mix::chime(int frames, int *ahead) const
{
    if (m_chime == None || m_chimeAt < m_now || m_chimeAt >= m_now + frames)
        return None;
    *ahead = int(m_chimeAt - m_now);
    return m_chime;
}

void Mix::advance(int frames)
{
    m_now += frames;
    std::erase_if(m_once, [this](const Once &one) { return one.start + one.length <= m_now; });
    // The others come back when the chime has had its say.
    if (m_chime != None && m_now > m_chimeAt + seconds(0.2)) {
        m_chime = None;
        m_percent = -1;
        follow();
    }
}
