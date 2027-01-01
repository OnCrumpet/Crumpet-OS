#include "finder.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QUrlQuery>

using namespace Qt::StringLiterals;
using stations::Station;

static constexpr qint64 largest = 8'000'000;

Finder::Finder(const QString &cache, const QStringList &servers, QObject *parent) : QObject(parent), m_cache(cache), m_servers(servers), m_met(!servers.isEmpty())
{
    QDir().mkpath(cache);
}

void Finder::get(const QString &address, const Answer &then)
{
    QNetworkRequest request{QUrl(address)};
    // It asks each program to say what it is (https://api.radio-browser.info/howto). Nothing about the person or device.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"CrumpetOS-Listen/1.0"_s);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(10000);
    auto *reply = m_net.get(request);
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 got) { if (got > largest) reply->abort(); });
    connect(reply, &QNetworkReply::finished, this, [reply, then] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError)
            qWarning() << "Radio Browser:" << reply->errorString();
        then(reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray());
    });
}

/// Which servers there are now. It asks for that, as they come and go.
void Finder::meet(std::function<void()> then)
{
    if (m_met) {
        then();
        return;
    }
    m_waiting << std::move(then);
    if (m_waiting.size() > 1)
        return;
    get(u"https://all.api.radio-browser.info/json/servers"_s, [this](const QByteArray &answer) {
        QStringList names;
        for (const auto &one : QJsonDocument::fromJson(answer).array())
            if (const QString name = one[u"name"].toString(); name.endsWith(".api.radio-browser.info"_L1) && !name.contains(u'/') && !name.contains(u'@'))
                names << u"https://"_s + name;
        names.removeDuplicates();
        m_met = !names.isEmpty();
        // Those of December 2026, if that name does not answer.
        m_servers = m_met ? names : QStringList{u"https://de1.api.radio-browser.info"_s, u"https://fi1.api.radio-browser.info"_s};
        // Not everybody the same one first.
        std::shuffle(m_servers.begin(), m_servers.end(), *QRandomGenerator::global());
        for (const auto &one : std::exchange(m_waiting, {}))
            one();
    });
}

void Finder::ask(const QString &what, std::function<bool(const QByteArray &)> good, Answer then)
{
    meet([this, what, good = std::move(good), then = std::move(then)] { askOne(what, m_servers, good, then); });
}

void Finder::askOne(const QString &what, QStringList servers, const std::function<bool(const QByteArray &)> &good, const Answer &then)
{
    const QString server = servers.takeFirst();
    get(server + what, [this, what, server, servers, good, then](const QByteArray &answer) {
        const bool fine = good(answer);
        if (!fine) { // Not first the next time.
            m_servers.removeAll(server);
            m_servers << server;
        }
        if (!fine && !servers.isEmpty()) {
            askOne(what, servers, good, then);
            return;
        }
        then(fine ? answer : QByteArray());
        if (!fine)
            Q_EMIT unanswered();
    });
}

static bool isList(const QByteArray &answer)
{
    bool good = false;
    stations::read(answer, &good);
    return good;
}

static QString search(std::initializer_list<std::pair<QString, QString>> about, int most)
{
    QUrlQuery query;
    for (const auto &[name, value] : about)
        query.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    query.addQueryItem(u"hidebroken"_s, u"true"_s);
    query.addQueryItem(u"order"_s, u"clickcount"_s);
    query.addQueryItem(u"reverse"_s, u"true"_s);
    query.addQueryItem(u"limit"_s, QString::number(most));
    return u"/json/stations/search?"_s + query.toString(QUrl::FullyEncoded);
}

void Finder::country(const QString &code, bool fresh, Done done)
{
    // It becomes the name of a file.
    if (!code.isEmpty() && (code.size() != 2 || code[0] < u'A' || code[0] > u'Z' || code[1] < u'A' || code[1] > u'Z')) {
        done({}, false);
        return;
    }
    const QString kept = m_cache + u"/stations-"_s + code + u".json"_s;
    QByteArray before;
    if (QFile file(kept); file.open(QIODevice::ReadOnly))
        before = file.readAll();
    const auto age = QFileInfo(kept).lastModified().secsTo(QDateTime::currentDateTime());
    // Older ones are shown at once as well, and asked for again meanwhile, for the next time: a list that is replaced
    // in front of somebody would move under their fingers.
    bool shown = false;
    if (!fresh && age >= 0 && age < longest)
        if (const auto all = stations::read(before); !all.isEmpty()) {
            done(all, true);
            if (age < patience)
                return;
            shown = true;
        }
    ask(code.isEmpty() ? search({}, most) : search({{u"countrycode"_s, code}}, most), isList, [kept, before, shown, done](const QByteArray &answer) {
        if (answer.isEmpty()) {
            done(stations::read(before), false);
            return;
        }
        const auto all = stations::read(answer);
        if (QSaveFile file(kept); !all.isEmpty() && file.open(QIODevice::WriteOnly)) {
            file.write(answer);
            file.commit();
        }
        if (!shown)
            done(all, true);
    });
}

void Finder::named(const QString &words, Done done)
{
    ask(search({{u"name"_s, words.left(100)}}, 120), isList, [done](const QByteArray &answer) { done(stations::read(answer), !answer.isEmpty()); });
}

void Finder::ofKind(const QString &kind, Done done)
{
    ask(search({{u"tag"_s, kind == "calm"_L1 ? u"chillout"_s : kind}}, 120), isList, [done](const QByteArray &answer) { done(stations::read(answer), !answer.isEmpty()); });
}

void Finder::again(const QString &id, Done done)
{
    ask(u"/json/stations/byuuid/"_s + QString::fromLatin1(QUrl::toPercentEncoding(id)), isList, [done](const QByteArray &answer) { done(stations::read(answer), !answer.isEmpty()); });
}

void Finder::count(const QString &id)
{
    ask(u"/json/url/"_s + QString::fromLatin1(QUrl::toPercentEncoding(id)), [](const QByteArray &answer) { return !answer.isEmpty(); }, [](const QByteArray &) {});
}
