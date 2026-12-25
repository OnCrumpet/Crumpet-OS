// Games that a grown-up said yes to and that are not on this device yet: gets them from Flathub, one
// after the other, and says how it went.
#pragma once
#include <QHash>
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QVariantMap>

class Fetch : public QObject
{
    Q_OBJECT
public:
    /// Keeps what is still to come in `settings`.
    explicit Fetch(QSettings *settings, QObject *parent = nullptr);
    /// Each by its name on Flathub: "comes", or "failed".
    QVariantMap coming() const;
    /// How far the one is that is being fetched now, in percent: { its name: 45 }.
    QVariantMap far() const { return m_far < 0 ? QVariantMap() : QVariantMap{{m_now, m_far}}; }
    void add(const QString &id);
    /// Nobody wants it any more.
    void giveUp(const QString &id);
    /// All that is on this device now.
    void see(const QStringList &here);
    /// How long the entry of what was added may take to be seen.
    int patience = 20000;
Q_SIGNALS:
    void changed();
    void further();
    void came(const QString &id);
    void couldNot(const QString &id);

private:
    void next();
    void goesFurther(int far);
    void failed(const QString &id);
    QSettings *m_settings;
    QStringList m_coming, m_failed, m_here;
    QHash<QString, int> m_arriving; // added, but the entry was not seen yet: which time that was
    QProcess *m_process = nullptr;
    QString m_now;
    int m_far = -1;
    int m_times = 0;
};
