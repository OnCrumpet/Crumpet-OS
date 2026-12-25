#include "channels.h"
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>

using namespace Qt::StringLiterals;

static QJsonObject readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

static void writeFile(const QString &path, const QJsonObject &what)
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(QJsonDocument(what).toJson(QJsonDocument::Compact)) < 0 || !file.commit())
        qWarning("%s could not be written", qPrintable(path));
}

QString Channel::number() const
{
    if (!service.major)
        return {};
    return service.minor ? u"%1.%2"_s.arg(service.major).arg(service.minor) : QString::number(service.major);
}

Channels::Channels(const QString &folder, const QString &cache) : m_file(folder + u"/channels.json"_s), m_guideFile(cache + u"/guide.json"_s)
{
    const auto list = readFile(m_file)[u"channels"].toArray();
    for (const auto &value : list) {
        const auto o = value.toObject();
        Channel one;
        one.place = {o[u"system"].toString(), o[u"frequency"].toInteger(), o[u"width"].toInt()};
        one.service.program = o[u"program"].toInt();
        one.service.major = o[u"major"].toInt();
        one.service.minor = o[u"minor"].toInt();
        one.service.name = o[u"name"].toString();
        one.service.guide = o[u"id"].toString();
        one.service.radio = o[u"radio"].toBool();
        one.service.encrypted = o[u"encrypted"].toBool();
        one.service.hidden = o[u"hidden"].toBool();
        one.favourite = o[u"favourite"].toBool();
        one.away = o[u"away"].toBool();
        if (one.place.frequency > 0 && !one.id().isEmpty())
            m_all << one;
    }
    readGuide();
}

bool Channels::readGuide()
{
    const QDateTime of = QFileInfo(m_guideFile).lastModified();
    if (!of.isValid() || of == m_guideOf)
        return false;
    m_guideOf = of;
    const auto file = readFile(m_guideFile);
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    QHash<QString, Guide> guides;
    for (auto of = file.begin(); of != file.end(); ++of)
        for (const auto &value : of->toArray()) {
            const auto o = value.toArray();
            const Programme one{o[0].toInteger(), o[1].toInt(), o[2].toString(), o[3].toString(), 0};
            if (one.length > 0 && one.end() > now - 7200)
                guides[of.key()][one.start] = one;
        }
    // The search only runs while nobody watches, so what it wrote is newer than what is known here.
    add(guides);
    return true;
}

void Channels::save() const
{
    QJsonArray list;
    for (const Channel &one : m_all)
        list << QJsonObject{{u"system"_s, one.place.system}, {u"frequency"_s, one.place.frequency}, {u"width"_s, one.place.width}, {u"program"_s, one.service.program},
            {u"major"_s, one.service.major}, {u"minor"_s, one.service.minor}, {u"name"_s, one.service.name}, {u"id"_s, one.service.guide}, {u"radio"_s, one.service.radio},
            {u"encrypted"_s, one.service.encrypted}, {u"hidden"_s, one.service.hidden}, {u"favourite"_s, one.favourite}, {u"away"_s, one.away}};
    writeFile(m_file, {{u"channels"_s, list}});
}

void Channels::saveGuide()
{
    readGuide();
    QJsonObject all;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    for (const Channel &channel : m_all) {
        QJsonArray list;
        for (const Programme &one : m_guides.value(channel.id()))
            if (one.end() > now - 7200)
                list << QJsonArray{one.start, one.length, one.title, one.about};
        if (!list.isEmpty())
            all[channel.id()] = list;
    }
    writeFile(m_guideFile, all);
    m_guideOf = QFileInfo(m_guideFile).lastModified();
}

QList<Channel> Channels::shown() const
{
    QList<Channel> some;
    for (const Channel &one : m_all)
        if (!one.away && !one.service.encrypted && !one.service.hidden)
            some << one;
    return some;
}

int Channels::encrypted() const
{
    return int(std::count_if(m_all.begin(), m_all.end(), [](const Channel &one) { return one.service.encrypted; }));
}

int Channels::foundSoFar() const
{
    return int(std::count_if(m_found.begin(), m_found.end(), [](const Channel &one) { return !one.service.encrypted && !one.service.hidden; }));
}

void Channels::found(const News &news)
{
    for (const Service &service : news.services)
        // One that two masts send counts once: the first is as good.
        if (m_found.size() < 2000 && std::none_of(m_found.begin(), m_found.end(), [&](const Channel &one) { return one.id() == service.guide; }))
            m_found << Channel{news.place, service, false, false};
    add(news.guides);
}

bool Channels::finish()
{
    if (m_found.isEmpty())
        return false;
    for (Channel &one : m_found)
        for (const Channel &old : std::as_const(m_all))
            if (old.id() == one.id()) {
                one.favourite = old.favourite;
                one.away = old.away;
            }
    m_all = std::exchange(m_found, {});
    // Who looks for channels wants to see some.
    if (shown().isEmpty())
        for (Channel &one : m_all)
            one.away = false;
    sort(m_all);
    save();
    saveGuide();
    return true;
}

bool Channels::learn(const News &news)
{
    add(news.guides);
    bool changed = false;
    for (Channel &one : m_all)
        for (const Service &service : news.services)
            if (one.id() == service.guide && one.place == news.place) {
                Service now = service;
                // The numbers come later than the names.
                if (!now.major) {
                    now.major = one.service.major;
                    now.minor = one.service.minor;
                }
                // One that is encrypted for a while says so when it is on. Only a search changes who is on the list.
                now.encrypted = one.service.encrypted;
                now.hidden = one.service.hidden;
                changed |= !(now == one.service);
                one.service = now;
            }
    if (changed) {
        sort(m_all);
        save();
    }
    return changed;
}

bool Channels::knows(const QString &id) const
{
    const auto is = [&](const Channel &one) { return one.id() == id; };
    return std::any_of(m_all.begin(), m_all.end(), is) || std::any_of(m_found.begin(), m_found.end(), is);
}

void Channels::add(const QHash<QString, Guide> &guides)
{
    const qint64 past = QDateTime::currentSecsSinceEpoch() - 86400;
    // Only what is new takes the place of the old: a fresh start of the tuner knows little at first.
    for (const auto &[name, guide] : guides.asKeyValueRange()) {
        if (!knows(name))
            continue; // A frequency can tell of any others, and of any number of them.
        Guide &here = m_guides[name];
        while (!here.isEmpty() && here.first().end() < past)
            here.erase(here.begin());
        for (const Programme &one : guide) {
            if (here.size() >= 2000 && !here.contains(one.start))
                continue;
            // What was moved: it lies across the new one, and began at another time.
            for (auto old = here.lowerBound(one.start - 86400); old != here.end() && old->start < one.end();)
                old = old->end() > one.start && old->start != one.start ? here.erase(old) : ++old;
            Programme &place = here[one.start];
            const QString about = place.title == one.title && one.about.isEmpty() ? place.about : one.about;
            place = one;
            place.about = about;
        }
    }
    // A real one has a hundredth of that. Should it be a hostile one, what comes next is as good.
    qint64 size = 0;
    for (const Guide &guide : std::as_const(m_guides))
        for (const Programme &one : guide)
            size += 200 + (one.title.size() + one.about.size()) * 2;
    if (size > 64 << 20)
        m_guides.clear();
}

void Channels::sort(QList<Channel> &list) const
{
    std::stable_sort(list.begin(), list.end(), [](const Channel &a, const Channel &b) {
        const auto key = [](const Channel &one) { return std::tuple(one.service.major ? one.service.major : 100000, one.service.minor, one.service.radio); };
        return key(a) != key(b) ? key(a) < key(b) : a.service.name.localeAwareCompare(b.service.name) < 0;
    });
}

void Channels::setFavourite(const QString &id, bool is)
{
    for (Channel &one : m_all)
        if (one.id() == id)
            one.favourite = is;
    save();
}

void Channels::setAway(const QString &id, bool is)
{
    for (Channel &one : m_all)
        if (one.id() == id)
            one.away = is;
    save();
}

QList<Place> Channels::places() const
{
    QList<Place> all;
    for (const Channel &one : m_all)
        if (!all.contains(one.place))
            all << one.place;
    return all;
}

QList<Programme> Channels::guide(const QString &id, qint64 from, qint64 to) const
{
    QList<Programme> some;
    const auto guide = m_guides.constFind(id);
    if (guide == m_guides.cend())
        return some;
    for (auto one = guide->lowerBound(from - 86400); one != guide->end() && one->start < to; ++one) {
        // One that is said to last into the next ends where that begins.
        if (!some.isEmpty() && some.last().end() > one->start)
            some.last().length = int(one->start - some.last().start);
        some << *one;
    }
    some.removeIf([from](const Programme &one) { return one.end() <= from || one.length <= 0; });
    return some;
}

int Channels::find(const QList<Channel> &shown, const QString &typed)
{
    const auto is = [&](auto text) {
        for (int i = 0; i < shown.size(); ++i)
            if (text(shown[i]) == typed)
                return i;
        return -1;
    };
    int at = is([](const Channel &one) { return one.number(); });
    // "5" is the first of 5.1, 5.2 and so on. Many remotes have no dot, so "51" is 5.1 too.
    if (at < 0)
        at = is([](const Channel &one) { return one.service.major ? QString::number(one.service.major) : QString(); });
    if (at < 0)
        at = is([](const Channel &one) { return one.number().remove(u'.'); });
    return at;
}
