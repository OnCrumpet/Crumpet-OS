// What plays right now, in whatever app, and the few things one wants to do with it from the
// quick menu. Apps say it over MPRIS, as they do to every Linux desktop. Only one plays at a time: a TV
// has one pair of speakers, and one that plays behind another could only be found in its own app.
#pragma once
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class Playing : public QObject
{
    Q_OBJECT
    /// { title, by, app, plays, next, previous }, or empty.
    Q_PROPERTY(QVariantMap now MEMBER m_now NOTIFY changed)
    Q_PROPERTY(bool plays READ plays NOTIFY changed)
public:
    explicit Playing(QObject *parent = nullptr);
    bool plays() const { return m_now.value(QStringLiteral("plays")).toBool(); }
    /// Goes on, or stops where it is.
    Q_INVOKABLE void toggle() { say(QStringLiteral("PlayPause")); }
    Q_INVOKABLE void next() { say(QStringLiteral("Next")); }
    Q_INVOKABLE void previous() { say(QStringLiteral("Previous")); }
Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void look() { m_soon.start(); }

private:
    struct Player { QVariantMap says; QString app, id; qint64 last = 0; };
    void ask(const QString &name);
    void settle();
    void quieten(const QString &other);
    void say(const QString &what);
    QHash<QString, Player> m_players;
    QElapsedTimer m_since;
    QString m_name;
    QVariantMap m_now;
    QTimer m_soon;
};
