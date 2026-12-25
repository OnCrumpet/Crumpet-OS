// One picture of a stopped film after another, forwards or back. Films say how long each picture
// stays, and many from phones do so differently for every picture: so a step starts from the
// picture on the screen, and counts no pictures per second.
#pragma once
#include <QByteArrayView>
#include <QElapsedTimer>
#include <QObject>

class Steps : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    /// Whether Qt finds the exact moment in a film that starts like this. In those of camcorders and
    /// DVDs it lands on the next whole picture, up to seconds later, so that "back" would go on.
    static bool finds(QByteArrayView start);
    /// Forwards with 1, back with -1. While the picture of the last step is on its way, a press waits
    /// for its turn. A HELD key does not, so it goes as fast as the film can be opened, and stops
    /// when it is let go.
    void step(int by, qint64 duration, bool held = false);
    /// The film goes on, or somewhere else: nothing waits any more.
    void stop() { m_by = m_waiting = 0; }
    /// The picture that is on the screen now, and until when it stays, in millionths of a second.
    void shown(qint64 start, qint64 end);
    /// The screen is empty: the sound goes on after the last picture, and a step led there.
    void nothing();
    /// How long a picture may take, in milliseconds.
    void setPatience(qint64 time) { m_patience = time; }
Q_SIGNALS:
    /// Show the picture of this moment, in milliseconds.
    void go(qint64 place);
    /// A step back led forwards, or the other way round. No use in trying again with this film.
    void lost();
private:
    void ask();
    qint64 m_start = -1, m_end = -1, m_place = 0, m_duration = 0, m_further = 0, m_last = -1;
    int m_by = 0; // 0: none is on its way.
    int m_waiting = 0;
    qint64 m_patience = 10000;
    QElapsedTimer m_since;
};
