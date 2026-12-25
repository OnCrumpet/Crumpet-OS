// What reads a broadcast, against broadcasts made here by the rules of the standards: ISO/IEC 13818-1
// for the packets, EN 300 468 for DVB and A/65 for North America. Nothing here was received from the air.
#include "../src/channels.h"
#include "../src/text.h"
#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <csignal>
#include <sys/resource.h>

using namespace Qt::StringLiterals;

namespace {
QByteArray number(quint32 value, int bytes)
{
    QByteArray out;
    while (bytes--)
        out += char(value >> 8 * bytes);
    return out;
}
QByteArray hex(const char *text) { return QByteArray::fromHex(text); }
QByteArray sized(const QByteArray &bytes) { return char(bytes.size()) + bytes; }

QByteArray section(int table, int of, const QByteArray &body, int which = 0)
{
    QByteArray one = char(table) + number(0xb000 | quint32(body.size() + 9), 2) + number(quint32(of), 2) + char(0xc1) + char(which) + char(which) + body;
    return one + number(crcOf(one), 4);
}
/// Cut into packets, as they are sent.
QByteArray packets(int pid, const QByteArray &section, int count = 0)
{
    QByteArray out, rest = '\0' + section;
    for (bool first = true; !rest.isEmpty(); first = false) {
        out += '\x47' + number((first ? 0x4000 : 0) | quint32(pid), 2) + char(0x10 | (count++ & 15)) + rest.first(qMin<qsizetype>(184, rest.size())).leftJustified(184, char(0xff));
        rest = rest.sliced(qMin<qsizetype>(184, rest.size()));
    }
    return out;
}
QByteArray stream(int pid, int packets, bool locked = false)
{
    QByteArray out;
    for (int i = 0; i < packets; ++i)
        out += '\x47' + number(quint32(pid), 2) + char((locked ? 0xd0 : 0x10) | (i & 15)) + QByteArray(184, char(i));
    return out;
}
/// Two channels: 3 with a picture on 0x31 and sound on 0x34, 4 on 0x41.
QByteArray lists(bool locked = false)
{
    return packets(0, section(0, 9, hex("0003e0300004e040")))
        + packets(0x30, section(2, 3, hex("e031f000") + (locked ? hex("02e031f0060904aaaae123") : hex("02e031f000")) + hex("81e034f000")))
        + packets(0x40, section(2, 4, hex("e041f0001be041f000")));
}

qint64 now() { return QDateTime::currentSecsSinceEpoch(); }

QByteArray mss(const QByteArray &latin) { return hex("01656e67010000") + sized(latin); }
quint32 gps(qint64 time) { return quint32(time - 315964800 + 18); }
struct Show { int id; qint64 start; int length; QByteArray title; };
QByteArray atscGuide(int source, const QList<Show> &shows, int which = 0)
{
    QByteArray body = '\0' + QByteArray(1, char(shows.size()));
    for (const Show &one : shows)
        body += number(0xc000 | quint32(one.id), 2) + number(gps(one.start), 4) + number(0xd00000 | quint32(one.length), 3) + sized(mss(one.title)) + hex("f000");
    return packets(0x1d00, section(0xcb, source, body, which));
}
QByteArray atscChannel(const QString &name, int major, int minor, int program, int source, int flags = 0)
{
    QByteArray out;
    for (int i = 0; i < 7; ++i)
        out += number(i < name.size() ? name[i].unicode() : 0, 2);
    return out + number(0xf00000 | quint32(major << 10 | minor), 3) + hex("0400000000") + number(1, 2) + number(quint32(program), 2) + number(quint32(0x0dc2 | flags), 2) + number(quint32(source), 2) + hex("fc00");
}
/// 5.1 and 5.2, of which the second is encrypted, and the guide of the first.
QByteArray atsc()
{
    return lists() + packets(0x1ffb, section(0xc8, 1, hex("0002") + atscChannel(u"HARBOR"_s, 5, 1, 3, 7) + atscChannel(u"VAULT"_s, 5, 2, 4, 8, 0x2000) + hex("fc00")))
        + packets(0x1ffb, section(0xcd, 0, '\0' + number(gps(now()), 4) + char(18) + hex("0000")))
        + packets(0x1ffb, section(0xc7, 0, hex("000002") + hex("0100fd00e100000400f000") + hex("0200fe00e100000400f000") + hex("f000")));
}

QByteArray dvbTime(qint64 time, int length)
{
    const auto two = [](qint64 v) { return char(v / 10 << 4 | v % 10); };
    const auto of = [&](qint64 s) { return QByteArray() + two(s / 3600) + two(s / 60 % 60) + two(s % 60); };
    return number(quint32(time / 86400 + 40587), 2) + of(time % 86400) + of(length);
}
QByteArray dvbShow(const Show &one, const QByteArray &brief, const QList<QByteArray> &more = {})
{
    QByteArray about = '\x4d' + sized("eng" + sized(one.title) + sized(brief));
    for (int i = 0; i < more.size(); ++i)
        about += '\x4e' + sized(char(i << 4 | (more.size() - 1)) + QByteArray("eng") + '\0' + sized(more[i]));
    return number(quint32(one.id), 2) + dvbTime(one.start, one.length) + number(quint32(0x8000 | about.size()), 2) + about;
}
QByteArray dvbGuide(int service, const QByteArray &shows, int table = 0x50, int which = 0)
{
    return packets(0x12, section(table, service, hex("0009233a0050") + shows, which));
}
QByteArray dvbNames()
{
    const auto one = [](int program, int type, const QByteArray &name, int flags = 0) {
        const QByteArray about = '\x48' + sized(char(type) + sized("Maker") + sized(name));
        return number(quint32(program), 2) + '\xff' + number(quint32(0x8000 | flags | about.size()), 2) + about;
    };
    return packets(0x11, section(0x42, 9, hex("233aff") + one(3, 0x19, "Hafen") + one(4, 0x02, "Welle") + one(99, 0x19, "Elsewhere") + one(5, 0x0c, "Data")));
}
QByteArray dvbNumbers()
{
    // The same program on another frequency has another number.
    const QByteArray mine = hex("8308") + hex("0003fc11") + hex("0004fc46"), other = hex("8304") + hex("0003fc63");
    const QByteArray inner = hex("0009233a") + number(0xf000 | quint32(mine.size()), 2) + mine + hex("000a233a") + number(0xf000 | quint32(other.size()), 2) + other;
    return packets(0x10, section(0x40, 0x233a, hex("f000") + number(0xf000 | quint32(inner.size()), 2) + inner));
}

QString readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}
void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size());
}
const Place there{u"ATSC"_s, 473000000, 6000000};
}

class LiveTest : public QObject
{
    Q_OBJECT
private slots:
    // --- The texts
    void textsOfDvb_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<QString>("text");
        QTest::newRow("plain") << QByteArray("Tagesschau") << u"Tagesschau"_s;
        QTest::newRow("an accent comes before its letter") << QByteArray("K\xc8o" "ln Caf\xc2" "e") << u"Köln Café"_s;
        QTest::newRow("an accent at the end") << QByteArray("a\xc8") << u"a"_s;
        QTest::newRow("Cyrillic") << QByteArray("\x01\xbf\xde\xdb\xd5") << u"Поле"_s;
        QTest::newRow("Western, the long way") << QByteArray("\x10\x00\x0f\xa4 5", 6) << u"€ 5"_s;
        QTest::newRow("UTF-8") << QByteArray("\x15") + u"Čočka"_s.toUtf8() << u"Čočka"_s;
        QTest::newRow("UTF-16") << QByteArray("\x11\x04\x1f\x04\x3e") << u"По"_s;
        QTest::newRow("marks and line breaks") << QByteArray("\x86" "A\x87\x8a" "B") << u"A B"_s;
        QTest::newRow("line breaks in Cyrillic") << QByteArray("\x01\xbf\x8a\xbf") << u"П П"_s;
        QTest::newRow("a code of its own") << QByteArray("\x1f\x02\x11\x22") << QString();
        QTest::newRow("nothing") << QByteArray() << QString();
        QTest::newRow("only how it is written") << QByteArray("\x10") << QString();
    }
    void textsOfDvb()
    {
        QFETCH(QByteArray, bytes);
        QTEST(text::dvb(bytes), "text");
    }
    void textsOfAtsc()
    {
        QCOMPARE(text::atsc(mss("Caf\xe9")), u"Café"_s);
        QCOMPARE(text::atsc(hex("01656e6701003f04041f043e")), u"По"_s);
        QCOMPARE(text::atsc(hex("01656e670100040478") .first(5) + hex("00040178")), u"\u0478"_s);
        // Two parts of one text
        QCOMPARE(text::atsc(hex("01656e6702000002") + "Ab" + hex("000002") + "cd"), u"Abcd"_s);
        QCOMPARE(text::atsc({}), QString());
        QCOMPARE(text::atsc(hex("01656e670100003041")), QString()); // says it is longer than it is
    }
    void packedTexts()
    {
        // Packed by the tables C.4 and C.6 of A/65, which are what codes.h was compared with.
        QCOMPARE(text::atsc(hex("01656e67010100034365ec")), u"The News"_s);
        QCOMPARE(text::atsc(hex("01656e670102000bd7c07e2f842d3f8ea4d8c0")), u"The match of the week."_s);
        // Any bits have to end, and give letters.
        for (int seed = 0; seed < 2000; ++seed) {
            QRandomGenerator dice{quint32(seed)};
            QByteArray bytes(40, 0);
            for (char &one : bytes)
                one = char(dice.generate());
            for (const char how : {1, 2})
                for (const QChar c : text::atsc(hex("01656e6701") + how + '\0' + sized(bytes)))
                    QVERIFY(c.unicode() >= 0x20);
        }
    }

    // --- The packets
    void aTableInPieces()
    {
        const QByteArray long_ = section(0x42, 1, QByteArray(850, 'x')), brief = section(0x42, 2, "abc");
        const auto from = [](const QByteArray &bytes) {
            Sections one;
            QList<QByteArray> all;
            for (qsizetype at = 0; at < bytes.size(); at += packetSize)
                one.add(QByteArrayView(bytes).sliced(at, packetSize), [&](const QByteArray &whole) { all << whole; });
            return all;
        };
        const QByteArray sent = packets(0x11, long_);
        QCOMPARE(sent.size(), 5 * packetSize);
        QCOMPARE(from(sent), QList{long_});
        // One packet twice is as if it came once. One that is missing takes the table with it, not the next.
        QCOMPARE(from(sent.first(2 * packetSize) + sent.sliced(packetSize)), QList{long_});
        QCOMPARE(from(sent.first(2 * packetSize) + sent.sliced(3 * packetSize) + packets(0x11, brief, 5)), QList{brief});
        QByteArray damaged = sent;
        damaged[500] = '!';
        QCOMPARE(from(damaged), QList<QByteArray>());
        // The next begins in the packet in which one ends.
        QByteArray two = '\x47' + hex("401110") + '\0' + long_.first(183) + '\x47' + hex("001111") + long_.sliced(183, 184) + '\x47' + hex("001112") + long_.sliced(367, 184) + '\x47' + hex("001113") + long_.sliced(551, 184);
        const QByteArray end = long_.sliced(735);
        two += '\x47' + hex("401114") + sized(end) + brief.leftJustified(183 - end.size(), char(0xff));
        QCOMPARE(from(two), (QList{long_, brief}));
    }

    // --- What a frequency carries
    void channelsOfNorthAmerica()
    {
        Mux mux(true, u"here"_s);
        const qint64 start = now() / 60 * 60;
        mux.add(atsc());
        QVERIFY(mux.knowsServices());
        const auto all = mux.services();
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0], (Service{3, 5, 1, u"HARBOR"_s, u"here:7"_s, false, false, false}));
        QCOMPARE(all[1], (Service{4, 5, 2, u"VAULT"_s, u"here:8"_s, false, true, false}));
        mux.add(atscGuide(7, {{1, start, 1800, "News"}, {2, start + 1800, 3600, "Goal by Goal"}}));
        // The long text comes on its own.
        mux.add(packets(0x1e00, section(0xcc, 1, '\0' + number(7 << 16 | 2 << 2 | 2, 4) + mss("The match of the week"))));
        const Guide guide = mux.guides().value(u"here:7"_s);
        QCOMPARE(guide.size(), 2);
        QCOMPARE(guide.first(), (Programme{start, 1800, u"News"_s, {}, 1}));
        QCOMPARE(guide.last(), (Programme{start + 1800, 3600, u"Goal by Goal"_s, u"The match of the week"_s, 2}));
    }
    void theGuideChanges()
    {
        Mux mux(true, u"here"_s);
        const qint64 start = now() + 3600;
        mux.add(atsc() + atscGuide(7, {{1, start, 1800, "News"}, {2, start + 1800, 1800, "A film"}}));
        const int before = mux.changes();
        mux.add(atscGuide(7, {{1, start, 1800, "News"}, {2, start + 1800, 1800, "A film"}}));
        QCOMPARE(mux.changes(), before);
        // The match takes longer, and the film begins later.
        mux.add(atscGuide(7, {{1, start, 1800, "News"}, {2, start + 2700, 1800, "A film"}}));
        QVERIFY(mux.changes() > before);
        QCOMPARE(mux.guides()[u"here:7"_s].keys(), (QList<qint64>{start, start + 2700}));
    }
    void channelsOfDvb()
    {
        Mux mux;
        mux.add(lists() + dvbNames());
        QVERIFY(mux.knowsServices() && !mux.knowsNumbers());
        mux.add(dvbNumbers());
        QVERIFY(mux.knowsNumbers());
        // In whatever order they come
        Mux other;
        other.add(dvbNumbers() + dvbNames() + lists());
        QCOMPARE(other.services(), mux.services());
        const auto all = mux.services();
        QCOMPARE(all.size(), 2); // not the one of another frequency, and not the data
        QCOMPARE(all[0], (Service{3, 17, 0, u"Hafen"_s, u"9018.9.3"_s, false, false, false}));
        QCOMPARE(all[1], (Service{4, 70, 0, u"Welle"_s, u"9018.9.4"_s, true, false, false}));
    }
    void theGuideOfDvb()
    {
        Mux mux;
        const qint64 start = 1798200000 / 60 * 60 > now() ? 1798200000 / 60 * 60 : now() / 60 * 60;
        mux.add(dvbGuide(3, dvbShow({1, start, 5400, "Film"}, "Brief.", {"\x05" "Brief. And a lo", "\x05ng one."}) + dvbShow({2, start + 5400, 900, "News"}, "Short.", {"Other."})));
        const Guide guide = mux.guides().value(u"9018.9.3"_s);
        QCOMPARE(guide.size(), 2);
        QCOMPARE(guide.first(), (Programme{start, 5400, u"Film"_s, u"Brief. And a long one."_s, 1}));
        QCOMPARE(guide.last().about, u"Short. Other."_s);
        // In two bytes for each letter, where a sign that is left in the middle would break all that follow.
        mux.add(dvbGuide(4, dvbShow({3, start, 60, "Film"}, "", {hex("11041f043e"), hex("11043b0435")})));
        QCOMPARE(mux.guides()[u"9018.9.4"_s].first().about, u"Поле"_s);
        // "Now and next" says less, and takes nothing away.
        mux.add(dvbGuide(3, dvbShow({1, start, 5400, "Film"}, "Brief."), 0x4e));
        QCOMPARE(mux.guides()[u"9018.9.3"_s].first().about, u"Brief. And a long one."_s);
    }
    void encryptedByTheListOfParts()
    {
        Mux mux(true, u"here"_s);
        mux.add(lists(true) + atsc().sliced(lists().size()));
        QVERIFY(mux.services()[0].encrypted);
    }
    void stationsWithoutNames()
    {
        Mux mux(true, u"here"_s);
        mux.add(lists());
        QVERIFY(!mux.knowsServices());
        QCOMPARE(mux.nameless().size(), 2);
        QCOMPARE(mux.nameless()[0].guide, u"here:p3"_s);
    }
    void anythingCanCome()
    {
        // A weak signal, or somebody with a sender of their own: tables with a right checksum and nonsense in
        // them. With QT_FORCE_ASSERTS, as this is built, it stops at a read past the end.
        for (int seed = 0; seed < 3000; ++seed) {
            QRandomGenerator dice{quint32(seed)};
            Mux mux(seed % 2, u"x"_s);
            Filter filter(3);
            mux.add(seed % 2 ? atsc() : lists());
            for (int i = 0; i < 12; ++i) {
                QByteArray body(dice.bounded(400), 0);
                for (char &one : body)
                    one = char(dice.bounded(3) ? dice.bounded(12) : dice.bounded(256));
                static constexpr int kinds[][2] = {{0, 0}, {0x30, 2}, {0x11, 0x42}, {0x10, 0x40}, {0x12, 0x4e}, {0x12, 0x50}, {0x1ffb, 0xc7}, {0x1ffb, 0xc8}, {0x1ffb, 0xcd}, {0x1d00, 0xcb}, {0x1e00, 0xcc}};
                const auto &kind = kinds[dice.bounded(int(std::size(kinds)))];
                QByteArray bytes = packets(kind[0], section(kind[1], 3, body));
                if (dice.bounded(4) == 0)
                    bytes[dice.bounded(bytes.size())] = char(dice.generate());
                mux.add(bytes);
                filter.pick(bytes, mux.parts(3));
            }
            mux.services();
            mux.nameless();
        }
    }

    // --- One channel of it
    /// Whoever has a transmitter can send as many channels and programmes as fit.
    void moreThanThereCanBe()
    {
        QByteArray programs, names;
        Mux mux;
        for (int i = 1; i <= 2000; ++i) {
            programs += number(quint32(i), 2) + number(0xe100, 2);
            names += number(quint32(i), 2) + hex("ff80054803190000");
            if (i % 100 == 0) {
                mux.add(packets(0, section(0, 9, programs, i / 100)));
                mux.add(packets(0x11, section(0x42, 9, hex("233aff") + names, i / 100)));
                programs.clear();
                names.clear();
            }
        }
        QVERIFY(mux.knowsServices());
        QCOMPARE(mux.services().size(), 500);

        // 60 MB of guide, for channels that nobody has heard of.
        const QByteArray text = '\x4d' + sized("eng" + sized("A") + sized(QByteArray(240, 'x')));
        const auto show = [&](int id, qint64 start) { return number(quint32(id), 2) + dvbTime(start, 60) + number(quint32(0x8000 | text.size()), 2) + text; };
        const qint64 start = now() / 60 * 60;
        qsizetype largest = 0, last = 0;
        bool startedAnew = false;
        for (int i = 0; i < 6000; ++i) {
            QByteArray some;
            for (int j = 0; j < 14; ++j)
                some += show(j, start + j * 60);
            mux.add(dvbGuide(i, some));
            startedAnew |= mux.guides().size() < last;
            last = mux.guides().size();
            largest = qMax(largest, last);
        }
        QVERIFY(startedAnew);
        QVERIFY2(largest > 1000 && largest < 6000, qPrintable(QString::number(largest)));

        // What is years ahead would take the place of what is real.
        Mux other;
        other.add(dvbGuide(3, show(1, start) + show(2, start + 14 * 86400) + show(3, start + 400 * 86400)));
        QCOMPARE(other.guides().value(u"9018.9.3"_s).size(), 2);
    }
    void onlyItsOwnParts()
    {
        Mux mux(true, u"here"_s);
        const QByteArray all = lists() + stream(0x31, 3) + stream(0x41, 3) + stream(0x34, 1);
        mux.add(all);
        Filter filter(3);
        const QByteArray mine = filter.pick(all, mux.parts(3));
        QList<int> pids;
        for (qsizetype at = 0; at < mine.size(); at += packetSize)
            pids << ((mine[at + 1] & 0x1f) << 8 | uchar(mine[at + 2]));
        QCOMPARE(pids, (QList{0, 0x30, 0x31, 0x31, 0x31, 0x34}));
        // The list of channels names this one alone, and is a right one.
        Mux again;
        again.add(mine);
        QVERIFY(again.parts(3) && !again.parts(4));
        QVERIFY(!filter.encrypted());
        QCOMPARE(filter.pick(all, std::nullopt), QByteArray());
    }
    void encryptedPictures()
    {
        Mux mux;
        mux.add(lists());
        Filter filter(3);
        filter.pick(stream(0x31, 200, true), mux.parts(3));
        QVERIFY(!filter.encrypted());
        filter.pick(stream(0x31, 10, true), mux.parts(3));
        QVERIFY(filter.encrypted());
        filter.pick(stream(0x31, 1), mux.parts(3));
        QVERIFY(!filter.encrypted());
    }

    // --- Going back in it
    void keepsTheLastWhile()
    {
        QTemporaryDir folder;
        Store store(1 << 20, folder.path(), 1 << 30);
        const std::atomic<bool> stop = false;
        for (int i = 0; i < 40; ++i)
            store.add(QByteArray(100'000, char(i)), 1000 + i * 100);
        QCOMPARE(store.end(), 4'000'000);
        QVERIFY(store.begin() >= 4'000'000 - (1 << 20) && store.begin() < 4'000'000 - 700'000);
        qint64 place = 0; // long gone: it goes on with the oldest there is
        char byte = -1;
        QCOMPARE(store.read(place, &byte, 1, stop), 1);
        QCOMPARE(place, store.begin() + 1);
        QCOMPARE(int(byte), int(store.begin() / 100'000));
        QVERIFY(!store.full());
        QCOMPARE(store.placeAt(store.timeAt(3'600'000)), store.placeAt(4600));
        QVERIFY(qAbs(store.timeAt(3'600'000) - 4600) <= 200);
        QCOMPARE(store.placeAt(0), store.begin());
    }
    void pausedForLong()
    {
        QTemporaryDir folder;
        Store store(1 << 20, folder.path(), 8 << 20);
        const std::atomic<bool> stop = false;
        store.setLong(true);
        const auto add = [&](int from, int to) { for (int i = from; i < to; ++i) store.add(QByteArray(100'000, char(i)), i * 100); };
        const auto check = [&](int from, int to) {
            for (int i = from; i < to; ++i) {
                qint64 place = i * 100'000LL + 7;
                char byte = -1;
                if (store.read(place, &byte, 1, stop) != 1 || byte != char(i) || place != i * 100'000LL + 8)
                    return i;
            }
            return -1;
        };
        add(0, 60); // six times what fits into memory
        QCOMPARE(store.begin(), 0);
        QCOMPARE(check(0, 60), -1);
        QVERIFY(QDir(folder.path()).isEmpty()); // the file has no name
        // More than may be on the disk: the oldest goes, and the rest stays right.
        add(60, 200);
        QVERIFY(store.full());
        const int oldest = int(store.begin() / 100'000) + 1;
        QVERIFY2(oldest > 90 && oldest < 140, qPrintable(QString::number(oldest)));
        QCOMPARE(check(oldest, 200), -1);
        // Back at what is live the disk is free again, and it can be done anew.
        store.setLong(false);
        QVERIFY(store.begin() >= 20'000'000 - (2 << 20));
        store.setLong(true);
        add(200, 320);
        QCOMPARE(check(int(store.begin() / 100'000) + 1, 320), -1);
    }
    void withoutADisk()
    {
        Store store(1 << 20, u"/proc/nothing"_s, 1 << 30);
        store.setLong(true);
        for (int i = 0; i < 60; ++i)
            store.add(QByteArray(100'000, char(i)), i * 100);
        QVERIFY(store.full());
        qint64 place = 5'900'000;
        char byte = -1;
        QCOMPARE(store.read(place, &byte, 1, false), 1);
        QCOMPARE(int(byte), 59);
    }
    void theDiskGetsFull()
    {
        // Nothing can be written behind this many bytes, as if there was no more room.
        rlimit before{};
        QCOMPARE(::getrlimit(RLIMIT_FSIZE, &before), 0);
        const auto handler = std::signal(SIGXFSZ, SIG_IGN);
        rlimit tight = before;
        tight.rlim_cur = 5 << 20;
        QCOMPARE(::setrlimit(RLIMIT_FSIZE, &tight), 0);
        const auto undo = qScopeGuard([&] {
            ::setrlimit(RLIMIT_FSIZE, &before);
            std::signal(SIGXFSZ, handler);
        });
        QTemporaryDir folder;
        Store store(1 << 20, folder.path(), 1 << 30);
        store.setLong(true);
        for (int i = 0; i < 100; ++i)
            store.add(QByteArray(100'000, char(i)), i * 100);
        QVERIFY(store.full());
        // What fitted is still there, and right.
        QVERIFY2(store.end() - store.begin() > 4'500'000, qPrintable(QString::number(store.begin())));
        for (int i = int(store.begin() / 100'000) + 1; i < 100; ++i) {
            qint64 place = i * 100'000LL;
            char byte = -1;
            QCOMPARE(store.read(place, &byte, 1, false), 1);
            QCOMPARE(int(byte), i);
        }

        // Then not even what is there can be written anew. It stays, and so does the newest.
        const qint64 oldest = store.begin();
        tight.rlim_cur = 0;
        QCOMPARE(::setrlimit(RLIMIT_FSIZE, &tight), 0);
        for (int i = 100; i < 200; ++i)
            store.add(QByteArray(100'000, char(i)), i * 100);
        QVERIFY2(store.begin() - oldest < 1'000'000, qPrintable(QString::number(store.begin())));
        qint64 place = store.begin();
        QList<int> seen;
        while (place < store.end()) {
            QByteArray some(100'000 - place % 100'000, 0);
            const qint64 from = place;
            const qint64 got = store.read(place, some.data(), some.size(), false);
            QVERIFY(got > 0 && place > from);
            const int which = int((place - 1) / 100'000);
            QCOMPARE(int(uchar(some[got - 1])), which);
            if (seen.isEmpty() || seen.last() != which)
                seen << which;
        }
        QVERIFY(seen.contains(70) && !seen.contains(150) && seen.contains(195) && seen.contains(199));
    }
    void waitsForMore()
    {
        QTemporaryDir folder;
        Store store(1 << 20, folder.path(), 1 << 20);
        std::atomic<bool> stop = false;
        std::atomic<qint64> got = -1;
        std::thread reader([&] { qint64 place = 0; char byte; got = store.read(place, &byte, 1, stop); });
        store.add("x", 0);
        reader.join();
        QCOMPARE(got.load(), 1);
        reader = std::thread([&] { qint64 place = 1; char byte; got = store.read(place, &byte, 1, stop); });
        QTest::qSleep(50); // so that it already waits, as closing has to wake it
        store.close();
        reader.join();
        QCOMPARE(got.load(), 0);
    }

    // --- The list of channels
    void keepsWhatSomebodyChose()
    {
        QTemporaryDir folder;
        const qint64 start = now() / 60 * 60;
        const Service harbor{3, 5, 1, u"HARBOR"_s, u"a:7"_s}, vault{4, 5, 2, u"VAULT"_s, u"a:8"_s, false, true}, north{1, 2, 1, u"NORTH"_s, u"b:1"_s};
        News first{there, {harbor, vault}, {{u"a:7"_s, {{start, {start, 3600, u"News"_s, u"Long."_s, 1}}}}}}, second{{u"ATSC"_s, 57000000, 6000000}, {north}, {}};
        {
            Channels all(folder.path(), folder.path());
            all.begin();
            all.found(first);
            all.found(second);
            all.found(first);
            QCOMPARE(all.foundSoFar(), 2);
            QVERIFY(all.finish());
            QCOMPARE(all.encrypted(), 1);
            QCOMPARE(all.shown().size(), 2);
            QCOMPARE(all.shown()[0].name(), u"NORTH"_s); // 2.1 before 5.1
            all.setFavourite(u"a:7"_s, true);
            all.setAway(u"b:1"_s, true);
        }
        Channels all(folder.path(), folder.path());
        QCOMPARE(all.shown().size(), 1);
        QCOMPARE(all.shown()[0].place, there);
        QCOMPARE(all.shown()[0].service, harbor);
        QVERIFY(all.shown()[0].favourite);
        QCOMPARE(all.guide(u"a:7"_s, start, start + 1).value(0).about, u"Long."_s);
        // Looking again keeps that. Finding nothing keeps everything.
        all.begin();
        all.found(first);
        all.found(second);
        QVERIFY(all.finish());
        QVERIFY(all.shown().size() == 1 && all.shown()[0].favourite);
        all.begin();
        QVERIFY(!all.finish());
        QCOMPARE(all.all().size(), 3);
        // Who has put away all that there is, and looks again, wants to see something.
        all.setAway(u"a:7"_s, true);
        QVERIFY(all.shown().isEmpty());
        all.begin();
        all.found(first);
        all.found(second);
        QVERIFY(all.finish());
        QCOMPARE(all.shown().size(), 2);
        all.setAway(u"b:1"_s, true);
        // A channel gets another name, and the numbers are not known yet.
        Service renamed = harbor;
        renamed.name = u"HARBOR HD"_s;
        renamed.major = renamed.minor = 0;
        QVERIFY(all.learn({there, {renamed}, {}}));
        QCOMPARE(all.shown()[0].name(), u"HARBOR HD"_s);
        QCOMPARE(all.shown()[0].number(), u"5.1"_s);
        QVERIFY(!all.learn({there, {renamed}, {}}));
        // Encrypted for a while: whoever watches is told so, and is not to lose the channel.
        renamed.encrypted = renamed.hidden = true;
        QVERIFY(!all.learn({there, {renamed}, {}}));
        QCOMPARE(all.shown().size(), 1);
        Service open = vault; // And one that is not for a day does not come for good.
        open.encrypted = false;
        QVERIFY(!all.learn({there, {open}, {}}));
        QCOMPARE(all.shown().size(), 1);
    }
    void aDamagedFile()
    {
        QTemporaryDir folder;
        write(folder.filePath(u"channels.json"_s), R"({"channels":[7,{"name":"x"},{"frequency":-1,"id":"a"}]})");
        write(folder.filePath(u"guide.json"_s), R"({"a":[1,[],["x"]],"b":3})");
        const Channels all(folder.path(), folder.path());
        QVERIFY(all.all().isEmpty());
    }
    void twoWriteTheGuide()
    {
        QTemporaryDir folder;
        const qint64 start = now() / 60 * 60;
        const auto guide = [&](const QString &title) { return QHash<QString, Guide>{{u"a:7"_s, {{start, {start, 3600, title, {}, 1}}}}, {u"nobody"_s, {{start, {start, 3600, title, {}, 1}}}}}; };
        Channels app(folder.path(), folder.path());
        app.found({there, {{3, 5, 1, u"HARBOR"_s, u"a:7"_s}}, guide(u"Old"_s)});
        QVERIFY(app.finish());
        QVERIFY(app.guide(u"nobody"_s, start, start + 1).isEmpty()); // of a channel that is not in the list
        Channels timer(folder.path(), folder.path());
        QTest::qSleep(20); // Files know their time to a few milliseconds.
        timer.learn({there, {}, guide(u"New"_s)});
        timer.saveGuide();
        app.saveGuide();
        QCOMPARE(app.guide(u"a:7"_s, start, start + 1).value(0).title, u"New"_s);
        QCOMPARE(Channels(folder.path(), folder.path()).guide(u"a:7"_s, start, start + 1).value(0).title, u"New"_s);
        QVERIFY(!app.readGuide());
    }
    void theGuideHasNoOverlaps()
    {
        QTemporaryDir folder;
        Channels all(folder.path(), folder.path());
        all.found({there, {{3, 5, 1, u"A"_s, u"a"_s}}, {}});
        QVERIFY(all.finish());
        const qint64 zero = now() - 1000;
        const auto one = [zero](qint64 start, int length, const QString &title) { return std::pair(zero + start, Programme{zero + start, length, title, {}, 0}); };
        all.learn({there, {}, {{u"a"_s, Guide({one(1000, 600, u"A"_s), one(1600, 600, u"B"_s), one(2200, 600, u"C"_s)})}}});
        // B was put off by five minutes.
        all.learn({there, {}, {{u"a"_s, Guide({one(1900, 600, u"B"_s)})}}});
        const auto some = all.guide(u"a"_s, zero + 1100, zero + 5000);
        QStringList titles;
        for (qsizetype i = 0; i < some.size(); ++i) {
            titles << some[i].title;
            QVERIFY(i == 0 || some[i - 1].end() <= some[i].start);
        }
        QCOMPARE(titles, (QStringList{u"A"_s, u"B"_s}));
        QCOMPARE(all.guide(u"a"_s, zero + 1600, zero + 5000).size(), 1);
        QVERIFY(all.guide(u"other"_s, 0, 5000).isEmpty());
    }
    void typedNumbers()
    {
        const auto channel = [](int major, int minor) { return Channel{there, {1, major, minor, {}, {}}, false, false}; };
        const QList<Channel> all{channel(5, 1), channel(5, 2), channel(11, 1), channel(51, 1), channel(0, 0)};
        QCOMPARE(Channels::find(all, u"5"_s), 0);
        QCOMPARE(Channels::find(all, u"5.2"_s), 1);
        QCOMPARE(Channels::find(all, u"52"_s), 1);
        QCOMPARE(Channels::find(all, u"51"_s), 3); // there is one that is called so
        QCOMPARE(Channels::find(all, u"0"_s), -1);
        QCOMPARE(Channels::find(all, u"6"_s), -1);
    }

    // --- Where to look
    void frequencies()
    {
        const auto of = [](QLocale::Territory where, const QStringList &systems, bool everywhere = false) {
            QList<double> all;
            for (const Place &one : plan::places(where, systems, everywhere))
                all << double(one.frequency) / 1e6;
            return all;
        };
        const auto canada = of(QLocale::Canada, {u"ATSC"_s});
        QCOMPARE(canada.size(), 35); // 2 to 36
        QCOMPARE(canada.first(), 57);
        QCOMPARE(canada.last(), 605);
        QVERIFY(canada.contains(177) && canada.contains(213) && canada.contains(473));
        QCOMPARE(of(QLocale::SouthKorea, {u"ATSC"_s}).last(), 695); // 51
        const auto germany = of(QLocale::Germany, {u"DVBT"_s, u"DVBT2"_s});
        QCOMPARE(germany.size(), 2 * (8 + 28));
        QCOMPARE(germany.last(), 690);
        QVERIFY(of(QLocale::Australia, {u"DVBT"_s}).contains(529.5));
        QVERIFY(of(QLocale::Taiwan, {u"DVBT"_s}).contains(557));
        QVERIFY(of(QLocale::Germany, {u"DVBT"_s}, true).contains(850));
        QVERIFY(of(QLocale::Germany, {}).isEmpty());
    }

    // --- All of it, with a folder in the place of the tuner
    void findsAndWatches()
    {
        QTemporaryDir air, home;
        const qint64 start = now() / 60 * 60;
        QByteArray all;
        for (int i = 0; i < 30; ++i)
            all += atsc() + atscGuide(7, {{1, start, 1800, "News"}}) + stream(0x31, 50) + stream(0x41, 50);
        write(air.filePath(u"ATSC-473000000.ts"_s), all);
        qputenv("CRUMPET_LIVE_AIR", air.path().toLocal8Bit());
        QVERIFY(Tuner::plugged());

        Receiver receiver;
        QSignalSpy trouble(&receiver, &Receiver::trouble), news(&receiver, &Receiver::news), searching(&receiver, &Receiver::searching);
        const auto store = std::make_shared<Store>(8 << 20, home.path(), 8 << 20);
        receiver.watch(there, 3, store);
        QTRY_VERIFY_WITH_TIMEOUT(!news.isEmpty() && !trouble.isEmpty(), 20000);
        QCOMPARE(trouble.last()[0].value<Receiver::Trouble>(), Receiver::None);
        const News learned = news.last()[0].value<News>();
        QCOMPARE(learned.services.value(0).name, u"HARBOR"_s);
        QCOMPARE(learned.guides.value(learned.services.value(0).guide).value(start).title, u"News"_s);
        QByteArray some(packetSize, 0);
        qint64 place = 0;
        QCOMPARE(store->read(place, some.data(), some.size(), false), packetSize);
        QCOMPARE(some[0], '\x47');

        // Nothing is on this one, and nothing is encrypted there either.
        receiver.watch({u"ATSC"_s, 57000000, 6000000}, 3, store);
        QTRY_COMPARE_WITH_TIMEOUT(trouble.last()[0].value<Receiver::Trouble>(), Receiver::NoSignal, 20000);
        // Pulled out, and put in again.
        QVERIFY(QDir().rename(air.path(), air.path() + u"-away"_s));
        QTRY_COMPARE_WITH_TIMEOUT(trouble.last()[0].value<Receiver::Trouble>(), Receiver::NoTuner, 20000);
        QVERIFY(QDir().rename(air.path() + u"-away"_s, air.path()));
        receiver.watch(there, 3, store);
        QTRY_COMPARE_WITH_TIMEOUT(trouble.last()[0].value<Receiver::Trouble>(), Receiver::None, 20000);

        news.clear();
        receiver.search(QLocale::Canada, false);
        QTRY_VERIFY_WITH_TIMEOUT(!searching.isEmpty(), 20000);
        QCOMPARE(searching.last()[1].toInt(), 35);
        // Another order ends it at once, not when this frequency was given up after two and a half seconds.
        // A busy machine can take long for once.
        qint64 best = 99999;
        for (int i = 0; i < 5 && best > 2000; ++i) {
            receiver.rest();
            receiver.search(QLocale::Canada, false);
            QTRY_VERIFY_WITH_TIMEOUT(!searching.isEmpty() && searching.last()[0].toInt() == 0, 20000);
            QTest::qWait(100);
            searching.clear();
            QElapsedTimer since;
            since.start();
            receiver.search(QLocale::Canada, false);
            QTRY_VERIFY_WITH_TIMEOUT(!searching.isEmpty(), 20000);
            best = qMin(best, since.elapsed());
        }
        QVERIFY2(best < 2000, qPrintable(QString::number(best)));
        qunsetenv("CRUMPET_LIVE_AIR");
    }
    void looksForChannels()
    {
        QTemporaryDir air;
        const qint64 start = now() / 60 * 60;
        QByteArray named, nameless, dvb;
        for (int i = 0; i < 30; ++i) {
            named += atsc() + atscGuide(7, {{1, start, 1800, "News"}}) + stream(0x31, 50);
            nameless += lists() + stream(0x31, 50);
            dvb += lists() + dvbNames() + stream(0x31, 50);
        }
        write(air.filePath(u"ATSC-473000000.ts"_s), named);
        write(air.filePath(u"ATSC-533000000.ts"_s), nameless);
        write(air.filePath(u"DVBT-474000000.ts"_s), dvb);
        write(air.filePath(u"DVBT2-474000000.ts"_s), dvb);
        qputenv("CRUMPET_LIVE_AIR", air.path().toLocal8Bit());
        const auto undo = qScopeGuard([] { qunsetenv("CRUMPET_LIVE_AIR"); });
        Receiver receiver;
        receiver.patience = {250, 1000, 1500, 2500};
        QSignalSpy trouble(&receiver, &Receiver::trouble), news(&receiver, &Receiver::news), searching(&receiver, &Receiver::searching);
        const auto ended = [&] { return !searching.isEmpty() && searching.last()[0] == searching.last()[1]; };
        const auto learned = [&](int at) { return news.value(at).value(0).value<News>(); };

        const Place unnamed{u"ATSC"_s, 533000000, 6000000}, nothing{u"ATSC"_s, 57000000, 6000000}, old{u"DVBT"_s, 474000000, 8000000}, later{u"DVBT2"_s, 474000000, 8000000};
        QElapsedTimer since;
        since.start();
        receiver.search(QLocale::AnyTerritory, false, {nothing, there, unnamed, old, later});
        QTRY_VERIFY_WITH_TIMEOUT(ended(), 40000);
        QVERIFY(since.elapsed() > 3 * 2500); // It listened for the guide.
        QCOMPARE(news.size(), 3); // The frequency that both kinds have counts once.
        QCOMPARE(learned(0).place, there);
        QCOMPARE(learned(0).services.size(), 2);
        QCOMPARE(learned(0).guides.value(learned(0).services[0].guide).value(start).title, u"News"_s);
        QCOMPARE(learned(1).place, unnamed);
        QVERIFY(!learned(1).services.isEmpty());
        QCOMPARE(learned(2).place, old);
        QCOMPARE(learned(2).services.value(0).name, u"Hafen"_s);

        // Pulled out where there is no signal, which is most of the time.
        receiver.patience.signal = 60000;
        searching.clear();
        trouble.clear();
        receiver.search(QLocale::AnyTerritory, false, {nothing, there});
        QTRY_VERIFY_WITH_TIMEOUT(!searching.isEmpty() && !trouble.isEmpty(), 20000);
        const QString away = air.path() + u"-away"_s;
        QVERIFY(QDir().rename(air.path(), away));
        const bool heard = QTest::qWaitFor([&] { return trouble.last()[0].value<Receiver::Trouble>() == Receiver::NoTuner; }, 20000);
        QVERIFY(QDir().rename(away, air.path()));
        QVERIFY(heard);
        QVERIFY(!ended());
    }

    void everyLanguageHasEveryText()
    {
        const QDir here(QStringLiteral(LIVE_DIR));
        QSet<QString> texts;
        for (const QString &folder : {u"ui"_s, u"src"_s})
            for (const QString &name : QDir(here.filePath(folder)).entryList({u"*.qml"_s, u"*.cpp"_s, u"*.h"_s})) {
                static const QRegularExpression text(u"(?:\\btr|qsTr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)"_s);
                for (auto found = text.globalMatch(readAll(here.filePath(folder) + u'/' + name)); found.hasNext();)
                    texts << found.next().captured(1);
            }
        QVERIFY(texts.size() > 30);
        const auto files = QDir(here.filePath(u"words"_s)).entryList({u"*.json"_s});
        QCOMPARE(files.size(), 11); // English needs none.
        const QString tile = readAll(here.filePath(u"session/io.github.oncrumpet.live.desktop"_s));
        for (const QString &name : files) {
            const auto words = QJsonDocument::fromJson(readAll(here.filePath(u"words/"_s + name)).toUtf8()).object();
            for (const QString &text : std::as_const(texts)) {
                const QString said = words[text].toString();
                QVERIFY2(!said.isEmpty(), qPrintable(name + u" lacks: "_s + text));
                for (const auto part : {"%1"_L1, "%2"_L1})
                    QVERIFY2(text.contains(part) == said.contains(part), qPrintable(name + u": "_s + said));
            }
            QCOMPARE(words.size(), texts.size());
            for (const auto line : {"Name["_L1, "Comment["_L1})
                QVERIFY2(tile.contains(line + name.section(u'.', 0, 0) + "]="_L1), qPrintable(name));
        }
    }
};
QTEST_GUILESS_MAIN(LiveTest)
#include "live.moc"
