// One picture of a stopped film after another, forwards or back. Films say how long each picture
// stays, and many from phones do so differently for every picture: so a step starts from the
// picture on the screen, and counts no pictures per second.
#pragma once
#include <QElapsedTimer>
#include <QObject>

class Steps : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    /// Forwards with 1, back with -1. Does nothing while the picture of the last step is on its
    /// way, so a held key goes as fast as the film can be opened, and stops when it is let go.
    void step(int by, qint64 duration);
    /// The picture that is on the screen now, and until when it stays, in millionths of a second.
    void shown(qint64 start, qint64 end);
Q_SIGNALS:
    /// Show the picture of this moment, in milliseconds.
    void go(qint64 place);
private:
    void ask();
    qint64 m_start = -1, m_end = -1, m_place = 0, m_duration = 0, m_further = 0;
    int m_by = 0; // 0: none is on its way.
    QElapsedTimer m_since;
};
