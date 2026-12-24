// What a finger that starts on the strip at the bottom means. No screen in here: it is told
// where the finger is and when, in units of a phone 390 wide and in milliseconds.
#pragma once
#include <QList>
#include <QPointF>

class Swipe
{
public:
    enum Means {
        Nothing,  ///< back to where it was
        Home,     ///< a push upwards
        Switcher, ///< up, and resting there
        Older,    ///< to the right: the app used before this one
        Newer,    ///< to the left, back again
    };
    void begin(QPointF at, qint64 now);
    void move(QPointF at, qint64 now);
    /// The finger has come far enough and stays there.
    bool rests(qint64 now) const;
    Means end(qint64 now) const;
    QPointF gone() const { return m_seen.isEmpty() ? QPointF() : m_seen.constLast().at - m_from; }

private:
    struct Seen { QPointF at; qint64 when; };
    /// Units a second, over the last moment only: a finger that stopped has no speed.
    QPointF speed(qint64 now) const;
    QPointF m_from;
    QList<Seen> m_seen;
};
