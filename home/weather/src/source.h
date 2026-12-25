// Asks MET Norway for the forecast of a place, and keeps it. Its terms ask for a name in every
// request, for no more than four decimals, and not to ask again before the time it says.
// https://api.met.no/doc/TermsOfService
#pragma once
#include "forecast.h"
#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>

class Source : public QObject
{
    Q_OBJECT
public:
    explicit Source(QObject *parent = nullptr);
    struct Kept {
        QList<forecast::Step> steps;
        QDateTime fetched, expires;
    };
    /// What is known of a place, without asking anyone.
    Kept kept(double lat, double lon);
    /// Asks, but only if what is kept is too old and nothing is on its way.
    void look(double lat, double lon);
    bool looking(double lat, double lon) const { return m_asking.contains(nameOf(lat, lon)); }
    /// The last try did not work.
    bool failed(double lat, double lon) const { return m_failures.contains(nameOf(lat, lon)); }
    /// The person asks to try again now.
    void forgive() { m_failures.clear(); }
    /// The place was removed, so nothing of it stays here.
    void forget(double lat, double lon);
Q_SIGNALS:
    void changed();

private:
    struct File {
        QDateTime fetched, expires, written;
        QByteArray modified, body;
    };
    struct Failure { int times = 0; qint64 until = 0; };
    static QString nameOf(double lat, double lon);
    QString pathOf(const QString &name) const;
    File read(const QString &name) const;
    /// On a full disk it is kept here instead, or it would be asked for again and again.
    void keep(const QString &name, File file);
    bool write(const QString &name, const File &file) const;
    QNetworkAccessManager m_network;
    QString m_folder;
    QHash<QString, File> m_held;
    QSet<QString> m_asking;
    QHash<QString, Failure> m_failures;
    QHash<QString, std::pair<QDateTime, QList<forecast::Step>>> m_read;
};
