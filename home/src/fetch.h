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
    void add(const QString &id);
    /// Nobody wants it any more.
    void giveUp(const QString &id);
    /// All that is on this device now.
    void see(const QStringList &here);
    /// How long the entry of what was added may take to be seen.
    int patience = 20000;
Q_SIGNALS:
    void changed();
    void came(const QString &id);
    void couldNot(const QString &id);

private:
    void next();
    void failed(const QString &id);
    QSettings *m_settings;
    QStringList m_coming, m_failed, m_here;
    QHash<QString, int> m_arriving; // added, but the entry was not seen yet: which time that was
    QProcess *m_process = nullptr;
    QString m_now;
    int m_times = 0;
};
