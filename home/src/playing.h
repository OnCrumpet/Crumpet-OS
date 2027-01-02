// What plays right now, in whatever app, and the few things one wants to do with it from the
// quick menu. Apps say it over MPRIS, as they do to every Linux desktop. Only one plays at a time: a TV
// has one pair of speakers, and one that plays behind another could only be found in its own app.
#pragma once
#include "whose.h"
#include <QDeadlineTimer>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

/// But for the small second picture (corner.h), which goes on beside the large one.
class Playing : public QObject
{
    Q_OBJECT
    /// { title, by, app, plays, next, previous }, or empty.
    Q_PROPERTY(QVariantMap now MEMBER m_now NOTIFY changed)
    /// The same of the small picture.
    Q_PROPERTY(QVariantMap small MEMBER m_smallNow NOTIFY changed)
    /// Any at all, the small picture too.
    Q_PROPERTY(bool any MEMBER m_any NOTIFY changed)
    Q_PROPERTY(bool plays READ plays NOTIFY changed)
    /// What plays is the app in front, as with a film, and not music from behind.
    Q_PROPERTY(bool inFront MEMBER m_inFront NOTIFY changed)
public:
    explicit Playing(QObject *parent = nullptr);
    bool plays() const { return m_now.value(QStringLiteral("plays")).toBool(); }
    /// Of the app that is the small picture now, or of nobody.
    void setSmall(const Whose &small);
    bool playsFor(const Whose &whose) const;
    /// Of the app that somebody has before them, or of nobody.
    void setFront(const Whose &front);
    /// What this app last played goes on, also if the app stops it by itself in the next seconds, once.
    void goOn(const Whose &whose);
    /// Unless somebody goes somewhere else. Nobody: none goes on by itself any more.
    void rest(const Whose &whose = {});
    void stop(const Whose &whose);
    /// If it plays, all others stop but the small one.
    void letOnly(const Whose &whose);
    Q_INVOKABLE void toggleSmall();
    /// Goes on, or stops where it is.
    Q_INVOKABLE void toggle() { say(QStringLiteral("PlayPause")); }
    Q_INVOKABLE void next() { say(QStringLiteral("Next")); }
    Q_INVOKABLE void previous() { say(QStringLiteral("Previous")); }
Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void look() { m_soon.start(); }

private:
    struct Player { QVariantMap says; QString app, id, unit; qint64 last = 0; };
    void ask(const QString &name);
    void settle();
    void quieten(const QString &other);
    void say(const QString &what) { say(m_name, what); }
    void say(const QString &name, const QString &what);
    /// The one that plays, or else played last, of the small picture or of all others.
    QString best(bool small) const;
    QVariantMap about(const QString &name) const;
    bool ofSmall(const Player &one) const { return m_small.has(one.id, one.unit); }
    void play(const Whose &whose);
    QHash<QString, Player> m_players;
    QList<std::pair<Whose, QDeadlineTimer>> m_goOn;
    QElapsedTimer m_since;
    Whose m_small, m_front;
    QString m_name;
    QVariantMap m_now, m_smallNow;
    bool m_any = false, m_inFront = false;
    QTimer m_soon;
};
