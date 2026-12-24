// The finger on the strip, for the interface: Swipe with a clock.
#pragma once
#include "swipe.h"
#include <QElapsedTimer>
#include <QObject>

class Touch : public QObject
{
    Q_OBJECT
public:
    explicit Touch(QObject *parent = nullptr) : QObject(parent) { m_clock.start(); }
    Q_INVOKABLE void begin(qreal x, qreal y) { m_swipe.begin({x, y}, m_clock.elapsed()); }
    Q_INVOKABLE void move(qreal x, qreal y) { m_swipe.move({x, y}, m_clock.elapsed()); }
    Q_INVOKABLE bool rests() const { return m_swipe.rests(m_clock.elapsed()); }
    /// "home", "switcher", "older", "newer" or "stay".
    Q_INVOKABLE QString end() const
    {
        static const char *const names[] = {"stay", "home", "switcher", "older", "newer"};
        return QLatin1String(names[m_swipe.end(m_clock.elapsed())]);
    }

private:
    Swipe m_swipe;
    QElapsedTimer m_clock;
};
