// Asks Radio Browser for stations: only when somebody opens the radio, looks for something, or a station that
// was kept does not answer any more. README.md says what it learns by that.
#pragma once
#include "stations.h"
#include <QNetworkAccessManager>
#include <QObject>
#include <functional>

class Finder : public QObject
{
    Q_OBJECT
public:
    /// CACHE is where the last answers are kept. SERVERS are for the test.
    explicit Finder(const QString &cache, const QStringList &servers = {}, QObject *parent = nullptr);
    /// GOOD is false when nobody answered. Then there may be stations from an earlier time.
    using Done = std::function<void(const QList<stations::Station> &found, bool good)>;
    /// Those that are chosen most in a country, or with "" in the whole world, unsorted. FRESH: not what was kept.
    /// DONE is called a second time when kept ones were given and then nobody answered.
    void country(const QString &code, bool fresh, Done done);
    /// All over the world.
    void named(const QString &words, Done done);
    void ofKind(const QString &kind, Done done);
    /// One that was kept, which may have moved.
    void again(const QString &id, Done done);
    /// Radio Browser counts what is listened to, and sorts by it.
    void count(const QString &id);

    static constexpr int most = 400;
    /// How long an answer for a country is good, in seconds.
    int patience = 12 * 3600;
    /// And how long one is still shown while another is asked for.
    static constexpr int longest = 30 * 24 * 3600;
Q_SIGNALS:
    /// None of the servers did. After whoever asked has been told.
    void unanswered();
private:
    using Answer = std::function<void(const QByteArray &answer)>;
    /// GOOD says whether an answer is one. Else the next server is asked.
    void ask(const QString &what, std::function<bool(const QByteArray &)> good, Answer then);
    void askOne(const QString &what, QStringList servers, const std::function<bool(const QByteArray &)> &good, const Answer &then);
    void get(const QString &address, const Answer &then);
    void meet(std::function<void()> then);
    QNetworkAccessManager m_net;
    const QString m_cache;
    QStringList m_servers;
    QList<std::function<void()>> m_waiting;
    bool m_met = false;
};
