#include "kept.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

using namespace Qt::StringLiterals;
using stations::Station;

static QJsonObject read(const QString &file)
{
    QFile from(file);
    if (!from.open(QIODevice::ReadOnly))
        return {};
    const auto document = QJsonDocument::fromJson(from.readAll());
    if (!document.isObject()) {
        // Not written over: somebody may still get their stations out of it.
        QFile::remove(file + u".broken"_s);
        QFile::copy(file, file + u".broken"_s);
    }
    return document.object();
}

// Podcasts have a file of their own. After going back to an older system the app there writes the other one without
// what it does not know.
Kept::Kept(const QString &file, QObject *parent) : QObject(parent), m_file(file), m_showsFile(QFileInfo(file).path() + u"/podcasts.json"_s)
{
    const QJsonObject document = read(m_file), podcasts = read(m_showsFile);
    for (const auto &one : document[u"stations"].toArray())
        if (const Station station = stations::unpack(one.toObject()); !station.id.isEmpty() && !isOwn(station.id))
            m_own << station;
    for (const auto &one : podcasts[u"shows"].toArray())
        if (const shows::Show show = shows::unpack(one.toObject()); !show.feed.isEmpty() && !isShow(show.feed))
            m_shows << show;
    for (const auto &value : document[u"lately"].toArray()) {
        const QJsonObject one = value.toObject();
        const Heard heard{.kind = one[u"kind"].toString(), .station = stations::unpack(one), .album = one[u"album"].toString(), .name = one[u"name"].toString(), .by = one[u"by"].toString(), .cover = one[u"cover"].toString()};
        if (heard.kind != "episode"_L1 && !heard.id().isEmpty() && m_lately.size() < most)
            m_lately << heard;
    }
    for (const auto &value : podcasts[u"lately"].toArray()) {
        const QJsonObject one = value.toObject();
        const Heard heard{.kind = u"episode"_s, .album = one[u"album"].toString(), .name = one[u"name"].toString(), .by = one[u"by"].toString(), .cover = one[u"cover"].toString(),
            .feed = one[u"feed"].toString(), .address = one[u"address"].toString(), .length = one[u"length"].toInt(), .grown = one[u"grown"].toBool()};
        if (!heard.album.isEmpty() && stations::isOutside(heard.address) && !shows::safe(heard.feed).isEmpty() && m_lately.size() < most)
            m_lately.insert(qBound(0, one[u"place"].toInt(), int(m_lately.size())), heard);
    }
}

void Kept::save()
{
    QJsonArray own, followed, lately, episodes;
    for (const Station &one : std::as_const(m_own))
        own << stations::pack(one);
    for (const shows::Show &one : std::as_const(m_shows))
        followed << shows::pack(one);
    for (int i = 0; i < m_lately.size(); ++i) {
        const Heard &one = m_lately[i];
        if (one.kind == "episode"_L1) {
            episodes << QJsonObject{{u"place"_s, i}, {u"album"_s, one.album}, {u"name"_s, one.name}, {u"by"_s, one.by}, {u"cover"_s, one.cover}, {u"feed"_s, one.feed}, {u"address"_s, one.address}, {u"length"_s, one.length}, {u"grown"_s, one.grown}};
            continue;
        }
        QJsonObject out = one.kind == "station"_L1 ? stations::pack(one.station) : QJsonObject{{u"album"_s, one.album}, {u"name"_s, one.name}, {u"by"_s, one.by}, {u"cover"_s, one.cover}};
        out[u"kind"_s] = one.kind;
        lately << out;
    }
    QDir().mkpath(QFileInfo(m_file).path());
    const auto write = [](const QString &to, const QJsonObject &what) { QSaveFile file(to); return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(what).toJson()) > 0 && file.commit(); };
    const bool first = write(m_file, {{u"form"_s, 1}, {u"stations"_s, own}, {u"lately"_s, lately}});
    if (!write(m_showsFile, {{u"form"_s, 1}, {u"shows"_s, followed}, {u"lately"_s, episodes}}) || !first)
        Q_EMIT couldNot();
    Q_EMIT changed();
}

bool Kept::isOwn(const QString &id) const
{
    return std::any_of(m_own.begin(), m_own.end(), [&](const Station &one) { return one.id == id; });
}

void Kept::setOwn(const Station &station, bool is)
{
    if (isOwn(station.id) == is || station.id.isEmpty())
        return;
    if (is)
        m_own << station;
    else
        m_own.removeIf([&](const Station &one) { return one.id == station.id; });
    save();
}

bool Kept::isShow(const QString &feed) const
{
    return std::any_of(m_shows.begin(), m_shows.end(), [&](const shows::Show &one) { return one.feed == feed; });
}

void Kept::setShow(const shows::Show &show, bool is)
{
    if (isShow(show.feed) == is || show.feed.isEmpty())
        return;
    if (is)
        m_shows << show;
    else
        m_shows.removeIf([&](const shows::Show &one) { return one.feed == show.feed; });
    save();
}

void Kept::setGrown(const QString &feed)
{
    bool any = false;
    const auto mark = [&](auto &all) {
        for (auto &one : all)
            if (one.feed == feed && !feed.isEmpty() && !std::exchange(one.grown, true))
                any = true;
    };
    mark(m_shows);
    mark(m_lately);
    if (any)
        save();
}

void Kept::heard(const Heard &what)
{
    if (what.id().isEmpty())
        return;
    m_lately.removeIf([&](const Heard &one) { return one.kind == what.kind && one.id() == what.id(); });
    m_lately.prepend(what);
    if (m_lately.size() > most)
        m_lately.resize(most);
    save();
}

void Kept::renamed(const QString &playlist, const QString &to)
{
    const auto is = [&](const Heard &one) { return one.kind == "playlist"_L1 && one.album == playlist; };
    if (std::none_of(m_lately.begin(), m_lately.end(), is))
        return;
    if (to.isEmpty())
        m_lately.removeIf(is);
    for (Heard &one : m_lately)
        if (is(one))
            one.album = one.name = to;
    save();
}

void Kept::forgetLately()
{
    m_lately.clear();
    save();
}

void Kept::moved(const Station &station)
{
    bool any = false;
    const auto renew = [&](Station &one) {
        if (one.id == station.id && one.address != station.address) {
            one.address = station.address;
            any = true;
        }
    };
    for (Station &one : m_own)
        renew(one);
    for (Heard &one : m_lately)
        renew(one.station);
    if (any)
        save();
}
