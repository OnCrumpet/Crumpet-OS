#include "source.h"
#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

Source::Source(QObject *parent)
    : QObject(parent)
    , m_folder(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/crumpet-weather"_s)
{
}

/// Two decimals are about a kilometre. The places in the list have no more, and no more is sent.
QString Source::nameOf(double lat, double lon)
{
    return QString::number(lat, 'f', 2) + u'_' + QString::number(lon, 'f', 2);
}

QString Source::pathOf(const QString &name) const
{
    return m_folder + u'/' + name + u".json"_s;
}

Source::File Source::read(const QString &name) const
{
    if (const auto held = m_held.constFind(name); held != m_held.constEnd())
        return *held;
    QFile file(pathOf(name));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    // The first line says when, the rest is as it came.
    const auto head = QJsonDocument::fromJson(file.readLine());
    const auto when = [&](QLatin1StringView what) { return QDateTime::fromString(head[what].toString(), Qt::ISODate); };
    return {when("fetched"_L1), when("expires"_L1), QFileInfo(file).lastModified(), head["modified"_L1].toString().toLatin1(), file.readAll()};
}

void Source::keep(const QString &name, File file)
{
    m_held.remove(name);
    if (!write(name, file)) {
        file.written = file.fetched;
        m_held.insert(name, file);
    }
}

bool Source::write(const QString &name, const File &file) const
{
    QDir().mkpath(m_folder);
    QSaveFile out(pathOf(name));
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(QJsonObject{{u"fetched"_s, file.fetched.toString(Qt::ISODate)}, {u"expires"_s, file.expires.toString(Qt::ISODate)},
                                        {u"modified"_s, QString::fromLatin1(file.modified)}}).toJson(QJsonDocument::Compact) + '\n');
    out.write(file.body);
    return out.commit(); // If the disk is full, the old one stays.
}

Source::Kept Source::kept(double lat, double lon)
{
    const QString name = nameOf(lat, lon);
    const File file = read(name);
    auto &known = m_read[name];
    if (known.first != file.written)
        known = {file.written, forecast::read(file.body)};
    return {known.second, file.fetched, file.expires};
}

void Source::look(double lat, double lon)
{
    const QString name = nameOf(lat, lon);
    if (m_asking.contains(name) || m_failures.value(name).until > QDeadlineTimer::current().deadline())
        return;
    const File old = read(name);
    const QDateTime now = QDateTime::currentDateTimeUtc();
    // One from the future was fetched while the clock was wrong.
    if (old.expires > now && old.fetched <= now.addSecs(60))
        return;

    // For the tests: where to ask instead.
    QUrl url(qEnvironmentVariable("CRUMPET_WEATHER_SOURCE", u"https://api.met.no/weatherapi/locationforecast/2.0/complete"_s));
    url.setQuery(QUrlQuery{{u"lat"_s, name.section(u'_', 0, 0)}, {u"lon"_s, name.section(u'_', 1)}});
    QNetworkRequest request(url);
    // Its terms ask who is asking, and how to reach whoever made it.
    request.setHeader(QNetworkRequest::UserAgentHeader, u"CrumpetOS-Weather/1 https://github.com/OnCrumpet/Crumpet-OS"_s);
    // Or Qt would add the device's language, which is nobody's business.
    request.setRawHeader("Accept-Language", "en");
    if (!old.modified.isEmpty() && !old.body.isEmpty())
        request.setRawHeader("If-Modified-Since", old.modified);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(20000);
    m_asking << name;
    auto *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, name, old] {
        reply->deleteLater();
        const bool wanted = m_asking.remove(name);
        if (!wanted)
            return; // The place was removed meanwhile.
        const QDateTime now = QDateTime::currentDateTimeUtc();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        File file{now, {}, {}, reply->rawHeader("Last-Modified"), reply->readAll()};
        const bool same = status == 304 && !old.body.isEmpty();
        if (same) {
            file.body = old.body;
            if (file.modified.isEmpty())
                file.modified = old.modified;
        }
        if (same || (reply->error() == QNetworkReply::NoError && !forecast::read(file.body).isEmpty())) {
            // Qt's own reader of such dates does not know "GMT", which is what HTTP writes.
            QDateTime until = QLocale::c().toDateTime(QString::fromLatin1(reply->rawHeader("Expires")), u"ddd, dd MMM yyyy HH:mm:ss 'GMT'"_s);
            until.setTimeZone(QTimeZone::UTC);
            // Never sooner than ten minutes, whatever it says, and never later than six hours.
            file.expires = qBound(now.addSecs(600), until.isValid() ? until : now.addSecs(1800), now.addSecs(6 * 3600));
            keep(name, file);
            m_failures.remove(name);
        } else {
            // Too many requests, or not wanted: an hour of quiet. Else a little longer each time.
            auto &failure = m_failures[name];
            const int minutes = status == 429 || status == 403 ? 60 : QList<int>{1, 5, 15, 30}[qMin(failure.times, 3)];
            failure = {failure.times + 1, QDeadlineTimer(minutes * 60000).deadline()};
            qWarning("No forecast: %d %s", status, qPrintable(reply->errorString().section(u"http"_s, 0, 0)));
        }
        Q_EMIT changed();
    });
}

void Source::forget(double lat, double lon)
{
    const QString name = nameOf(lat, lon);
    m_asking.remove(name);
    m_failures.remove(name);
    m_read.remove(name);
    m_held.remove(name);
    QFile::remove(pathOf(name));
}
