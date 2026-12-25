#include "rules.h"
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDataStream>
#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace rules {

bool isSelf(const QHostAddress &address, const QList<QHostAddress> &own)
{
    bool four = false;
    // "::ffff:127.0.0.1" is 127.0.0.1 too.
    const quint32 plain = address.toIPv4Address(&four);
    const QHostAddress one = four ? QHostAddress(plain) : address;
    // 0.0.0.0/8 leads to the device itself on Linux.
    if (one.isNull() || one.isLoopback() || one == QHostAddress(QHostAddress::AnyIPv6) || (four && plain >> 24 == 0))
        return true;
    return std::any_of(own.begin(), own.end(), [&](const QHostAddress &mine) { return mine.isEqual(one, QHostAddress::TolerantConversion); });
}

bool mayFetch(const QUrl &url, const QList<QHostAddress> &own)
{
    if (!url.isValid() || (url.scheme() != "http"_L1 && url.scheme() != "https"_L1) || url.host().isEmpty())
        return false;
    const QString host = url.host().toLower();
    if (host == "localhost"_L1 || host == "localhost."_L1 || host.endsWith(".localhost"_L1) || host.endsWith(".localhost."_L1))
        return false;
    QHostAddress address;
    // Also "127.1" and "2130706433", which the C library takes for addresses.
    if (address.setAddress(host))
        return !isSelf(address, own) && !address.isMulticast() && !address.isBroadcast();
    return std::any_of(host.begin(), host.end(), [](QChar c) { return c.isLetter(); }) && !host.startsWith("0x"_L1);
}

bool isFromHome(const Item &item)
{
    const QString host = item.url.host();
    QHostAddress address;
    return address.setAddress(host) ? address.isPrivateUse() || address.isLinkLocal() : host.endsWith(".local"_L1, Qt::CaseInsensitive);
}

QString plain(const QString &text, int most)
{
    QString line;
    for (const char32_t c : text.toUcs4()) {
        const auto kind = QChar::category(c);
        if (kind == QChar::Other_Control || kind == QChar::Separator_Line || kind == QChar::Separator_Paragraph)
            line += u' ';
        // U+200D joins the parts of some emoji and letters. The others can turn writing around.
        else if ((kind != QChar::Other_Format || c == 0x200D) && kind != QChar::Other_Surrogate)
            line += QString::fromUcs4(&c, 1);
    }
    line = line.simplified();
    if (line.size() > most)
        line = line.first(line[most - 1].isHighSurrogate() ? most - 1 : most).trimmed() + u'…';
    return line;
}

bool isScreen(const Item &item) { return item.mime == "application/x-whep"_L1; }
bool isPicture(const Item &item) { return item.mime.startsWith("image/"_L1); }
bool isSound(const Item &item) { return item.mime.startsWith("audio/"_L1) && !item.mime.contains("mpegurl"_L1, Qt::CaseInsensitive); }

QString clock(double seconds)
{
    const qint64 all = std::isfinite(seconds) && seconds > 0 && seconds < 1e9 ? qint64(seconds) : 0;
    return u"%1:%2:%3"_s.arg(all / 3600).arg(all / 60 % 60, 2, 10, u'0').arg(all % 60, 2, 10, u'0');
}

double seconds(const QString &clock)
{
    const QStringList parts = clock.trimmed().split(u':');
    if (parts.size() != 3)
        return -1;
    double all = 0;
    for (const QString &part : parts) {
        bool good = false;
        const double number = part.toDouble(&good);
        if (!good || !(number >= 0 && number < 1e6))
            return -1;
        all = all * 60 + number;
    }
    return all;
}

static double within(const QJsonValue &value, double least, double most, double otherwise)
{
    return value.isDouble() && value.toDouble() >= least && value.toDouble() <= most ? value.toDouble() : otherwise;
}

static std::optional<Item> readItem(const QJsonObject &from)
{
    Item item;
    item.mime = from[u"container"].toString().section(u';', 0, 0).trimmed().toLower();
    item.url = QUrl(from[u"url"].toString(), QUrl::StrictMode);
    item.content = from[u"content"].toString().toUtf8();
    if (item.mime.isEmpty() || (item.url.isEmpty() && item.content.isEmpty()))
        return {};
    item.title = plain(from[u"metadata"][u"title"].toString(), 120);
    item.start = within(from[u"time"], 0, 1e7, 0);
    item.speed = within(from[u"speed"], 0.25, 4, 1);
    item.volume = within(from[u"volume"], 0, 1, -1);
    item.showFor = within(from[u"showDuration"], 1, 86400, 0);
    const QJsonObject headers = from[u"headers"].toObject();
    for (auto header = headers.begin(); header != headers.end(); ++header) {
        const QString line = header.key() + u": "_s + header->toString();
        // One header must not be able to bring more with it.
        const bool good = !header.key().isEmpty() && std::all_of(line.begin(), line.end(), [](QChar c) { return c >= u' ' && c < QChar(0x7f); });
        if (good && !header.key().contains(u':') && item.headers.size() < 50)
            item.headers << line;
    }
    return item;
}

QList<Item> readPlay(const QJsonObject &play, int *at)
{
    *at = 0;
    if (play[u"container"].toString().section(u';', 0, 0).trimmed() != "application/json"_L1) {
        const auto item = readItem(play);
        return item ? QList{*item} : QList<Item>();
    }
    // A list. One behind an address is not fetched: nothing found so far sends that.
    const QJsonObject list = QJsonDocument::fromJson(play[u"content"].toString().toUtf8()).object();
    QList<Item> items;
    const QJsonArray all = list[u"items"].toArray();
    for (const QJsonValue &one : all) {
        // All of them or none, or the numbers that the sender uses would mean others.
        const auto item = readItem(one.toObject());
        if (!item)
            return {};
        items << *item;
    }
    if (list[u"contentType"].toInt(-1) != 0 || items.isEmpty())
        return {};
    *at = std::clamp(list[u"offset"].toInt(), 0, int(items.size()) - 1);
    if (items[*at].volume < 0)
        items[*at].volume = within(list[u"volume"], 0, 1, -1);
    return items;
}

QList<Question> readQuestions(const QByteArray &packet)
{
    QList<Question> all;
    QDataStream in(packet);
    quint16 id, flags, questions, a, b, c;
    in >> id >> flags >> questions >> a >> b >> c;
    if (in.status() != QDataStream::Ok || flags & 0x8000 || questions > 50)
        return {};
    qsizetype at = 12;
    const auto byte = [&](qsizetype where) { return where < packet.size() ? quint8(packet[where]) : 0; };
    for (int i = 0; i < questions; ++i) {
        QByteArray name;
        qsizetype read = at, after = -1;
        // A name may go on in an earlier place. Never forward, or it could go round for ever.
        for (qsizetype before = at;;) {
            if (read >= packet.size())
                return {};
            const int length = byte(read);
            if (length >= 0xC0) {
                const qsizetype to = (length & 0x3F) << 8 | byte(read + 1);
                if (to >= before)
                    return {};
                if (after < 0)
                    after = read + 2;
                before = read = to;
                continue;
            }
            if (length > 63 || read + 1 + length > packet.size() || name.size() > 255)
                return {};
            ++read;
            if (!length)
                break;
            name += (name.isEmpty() ? "" : ".") + packet.sliced(read, length).toLower();
            read += length;
        }
        at = after < 0 ? read : after;
        if (at + 4 > packet.size())
            return {};
        all << Question{name, quint16(byte(at) << 8 | byte(at + 1))};
        at += 4;
    }
    return all;
}

static QByteArray named(const QList<QByteArray> &parts)
{
    QByteArray name;
    for (const QByteArray &part : parts)
        name += char(part.size()) + part;
    return name + '\0';
}

QByteArray whereToFind(const QString &name, const QByteArray &host, const QHostAddress &address, quint16 port, quint32 seconds)
{
    QByteArray own = name.toUtf8();
    while (own.size() > 63) // Not in the middle of a letter.
        own = QString::fromUtf8(own).chopped(1).toUtf8();
    const QByteArray kind = named({"_fcast", "_tcp", "local"}), us = named({own, "_fcast", "_tcp", "local"}), machine = named({host, "local"});
    QByteArray packet;
    QDataStream out(&packet, QIODevice::WriteOnly);
    out << quint16(0) << quint16(0x8400) << quint16(0) << quint16(4) << quint16(0) << quint16(0);
    const auto add = [&](const QByteArray &about, quint16 type, bool onlyOurs, const QByteArray &data) {
        out.writeRawData(about.constData(), about.size());
        out << type << quint16(onlyOurs ? 0x8001 : 1) << seconds << quint16(data.size());
        out.writeRawData(data.constData(), data.size());
    };
    QByteArray where, number;
    QDataStream(&where, QIODevice::WriteOnly) << quint16(0) << quint16(0) << port;
    QDataStream(&number, QIODevice::WriteOnly) << address.toIPv4Address();
    add(kind, 12, false, us);             // PTR: there is one of these, called so
    add(us, 33, true, where + machine);   // SRV: on this machine, at this port
    add(us, 16, true, QByteArray(1, 0));  // TXT: nothing more to say
    add(machine, 1, true, number);        // A: which has this address
    return packet;
}

}
