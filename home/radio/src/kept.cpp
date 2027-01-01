#include "kept.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

using namespace Qt::StringLiterals;
using stations::Station;

Kept::Kept(const QString &file, QObject *parent) : QObject(parent), m_file(file)
{
    QFile from(file);
    if (!from.open(QIODevice::ReadOnly))
        return;
    const auto document = QJsonDocument::fromJson(from.readAll());
    if (!document.isObject()) {
        // Not written over: somebody may still get their stations out of it.
        QFile::remove(file + u".broken"_s);
        QFile::copy(file, file + u".broken"_s);
        return;
    }
    for (const auto &one : document[u"stations"].toArray())
        if (const Station station = stations::unpack(one.toObject()); !station.id.isEmpty() && !isOwn(station.id))
            m_own << station;
    for (const auto &one : document[u"shows"].toArray())
        if (const shows::Show show = shows::unpack(one.toObject()); !show.feed.isEmpty() && !isShow(show.feed))
            m_shows << show;
    for (const auto &value : document[u"lately"].toArray()) {
        const QJsonObject one = value.toObject();
        Heard heard{one[u"kind"].toString(), stations::unpack(one), one[u"album"].toString(), one[u"name"].toString(), one[u"by"].toString(), one[u"cover"].toString(),
            one[u"feed"].toString(), one[u"address"].toString(), one[u"length"].toInt(), one[u"grown"].toBool()};
        if (heard.kind == "episode"_L1 && (!stations::isOutside(heard.address) || shows::safe(heard.feed).isEmpty()))
            continue;
        if (!heard.id().isEmpty() && m_lately.size() < most)
            m_lately << heard;
    }
}

void Kept::save()
{
    QJsonArray own, followed, lately;
    for (const Station &one : std::as_const(m_own))
        own << stations::pack(one);
    for (const shows::Show &one : std::as_const(m_shows))
        followed << shows::pack(one);
    for (const Heard &one : std::as_const(m_lately)) {
        QJsonObject out = one.kind == "station"_L1 ? stations::pack(one.station) : QJsonObject{{u"album"_s, one.album}, {u"name"_s, one.name}, {u"by"_s, one.by}, {u"cover"_s, one.cover}};
        out[u"kind"_s] = one.kind;
        if (one.kind == "episode"_L1) {
            out[u"feed"_s] = one.feed;
            out[u"address"_s] = one.address;
            out[u"length"_s] = one.length;
            out[u"grown"_s] = one.grown;
        }
        lately << out;
    }
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(QJsonObject{{u"form"_s, 1}, {u"stations"_s, own}, {u"shows"_s, followed}, {u"lately"_s, lately}}).toJson()) < 0 || !file.commit())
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
