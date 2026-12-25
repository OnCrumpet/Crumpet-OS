#include "mix.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtMath>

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
/// How long the players take to leave.
double leaving(Mix::Scene scene)
{
    switch (scene) {
    case Mix::Typing: return 4;
    case Mix::Alone: return 8;
    case Mix::Left: return 12;
    default: return 2;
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

/// How loud a layer is to be in this moment. The changes are few and small on purpose: this is
/// music for the background. Moving, pressing and the quick menu change nothing.
float Mix::wanted(Layer layer) const
{
    const bool bells = m_percent >= 0 && m_chime == None;
    if (isBell(layer)) {
        if (!bells || (layer == BellsHigh && m_percent < nearly))
            return away;
        return loud(layer == BellsHigh ? -1 : 0);
    }
    const bool bare = m_scene == Typing || m_scene == Left;
    if (layer == AmbienceAlone && !bare)
        return away;
    double decibels = 0;
    switch (m_scene) {
    case Home:
        if (layer == Kalimba)
            return away;
        break;
    case Child: // The same tune, on a thumb piano.
        if (layer == Vibraphone)
            return away;
        break;
    case Settings: // No tune beside things to read.
        if (layer != Bass && layer != Guitar && layer != Brushes && layer != Ambience)
            return away;
        decibels = layer == Brushes ? -4 : -2;
        break;
    case Alone:
        if (layer != Guitar && layer != Harp && layer != Ambience)
            return away;
        decibels = layer == Guitar ? -3 : 0;
        break;
    case Typing: // Nothing with a beat, for whoever looks for letters or thinks of a password.
    case Left:
        if (layer != Ambience && layer != AmbienceAlone)
            return away;
        break;
    }
    // The others make room for the bells, until the chime is over.
    if (m_percent >= 0)
        decibels -= layer == Harp ? 9 : layer == Vibraphone || layer == Kalimba ? 10 : 4;
    return loud(layer == Ambience && !bare ? decibels + ambience : decibels);
}

void Mix::moment(Scene scene, int percent, bool heard)
{
    // The chime of what is over comes first.
    if (m_chime == None)
        m_percent = percent;
    m_scene = scene;
    settle(heard);
}

void Mix::settle(bool heard)
{
    if (!heard) {
        // Nobody misses a chime for something that ended while a film was on.
        if (m_chime != None)
            m_percent = -1;
        m_chime = None;
        for (int i = 0; i < Layers; ++i)
            m_moves[i] = {wanted(Layer(i)), wanted(Layer(i)), m_now, 1};
        return;
    }
    for (int i = 0; i < Layers; ++i) {
        const auto layer = Layer(i);
        if (isBell(layer) && m_chime != None)
            continue;
        const float to = wanted(layer);
        if (to == m_moves[i].to)
            continue;
        if (isBell(layer))
            go(layer, to, next(m_now), 4);
        else if (to == away) // It leaves from the next beat on,
            go(layer, to, next(m_now), leaving(m_scene));
        else if (m_moves[i].to == away) // comes in with a bar,
            go(layer, to, next(m_now, true), 1.2);
        else // or only steps back or forward.
            go(layer, to, next(m_now), 3);
    }
}

void Mix::over(bool well)
{
    if (m_percent < 0 || m_chime != None)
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
    m_moves[layer] = {at(m_moves[layer], m_now), to, qMax(start, m_now), qMax<qint64>(1, seconds(takes))};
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

float Mix::at(const Move &move, qint64 when) const
{
    if (when <= move.start)
        return move.from;
    if (when >= move.start + move.takes)
        return move.to;
    const double part = double(when - move.start) / double(move.takes);
    return float(move.from + (move.to - move.from) * (0.5 - 0.5 * qCos(M_PI * part)));
}

float Mix::gain(Layer layer, int ahead) const
{
    return at(m_moves[layer], m_now + ahead);
}

bool Mix::sounds(Layer layer, int frames) const
{
    const Move &move = m_moves[layer];
    return at(move, m_now) > 0 || at(move, m_now + frames) > 0;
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
    // The others come back when the chime has had its say.
    if (m_chime != None && m_now > m_chimeAt + seconds(0.2)) {
        m_chime = None;
        m_percent = -1;
        settle(true);
    }
}
