// What may be fetched, what is shown of a name, and reading what strangers send.
#include "rules.h"
#include "xml.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QTest>
using namespace Qt::StringLiterals;

/// Without raw strings, in which moc loses its way: ' is ", and ^ is one inside a text.
static QByteArray quoted(QByteArray text) { return text.replace('\'', '"').replace("^", "\\\""); }

class Rules : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void fetching_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("may");
        for (const auto &[url, may] : {std::pair{"http://192.168.1.7:8080/film.mp4", true}, {"https://example.org/a.m3u8", true}, {"file:///etc/passwd", false},
                                       {"http://127.0.0.1/", false}, {"http://127.1/", false}, {"http://2130706433/", false}, {"http://0x7f000001/", false}, {"http://0.0.0.0/", false},
                                       {"http://localhost:631/", false}, {"http://a.localhost/", false}, {"http://[::1]/", false}, {"http://[::ffff:127.0.0.1]/", false}, {"http://[::]/", false},
                                       {"http://192.168.1.5/x", false}, {"http://[::ffff:192.168.1.5]/x", false}, {"ftp://192.168.1.7/a", false}, {"smb://192.168.1.7/a", false},
                                       {"concat:http://a|file:///b", false}, {"http:///x", false}, {"http://239.1.1.1/", false}, {"", false}})
            QTest::newRow(url) << QString::fromLatin1(url) << may;
    }
    void fetching()
    {
        QFETCH(QString, url);
        QTEST(rules::mayFetch(QUrl(url), {QHostAddress(u"192.168.1.5"_s)}), "may");
    }

    void names()
    {
        QCOMPARE(rules::plain(u" Priya’s\n\tphone \u202Egpj.exe"_s, 40), u"Priya’s phone gpj.exe"_s);
        QCOMPARE(rules::plain(QString(50, u'a'), 40), QString(40, u'a') + u'…');
        QCOMPARE(rules::plain(u"👩‍👧"_s, 40), u"👩‍👧"_s);
        QCOMPARE(rules::plain(QString(39, u'a') + u"👩"_s, 40), QString(39, u'a') + u'…');
    }

    void clocks()
    {
        QCOMPARE(rules::clock(3723.9), u"1:02:03"_s);
        QCOMPARE(rules::clock(qQNaN()), u"0:00:00"_s);
        QCOMPARE(rules::seconds(u"1:02:03.5"_s), 3723.5);
        for (const auto *bad : {"", "12", "1:2", "a:b:c", "-1:00:00", "1:nan:0", "1:2:3:4"})
            QCOMPARE(rules::seconds(QString::fromLatin1(bad)), -1.0);
    }

    void playing()
    {
        int at = 5;
        const auto read = [&](const QByteArray &json) { return rules::readPlay(QJsonDocument::fromJson(json).object(), &at); };
        auto items = read(quoted("{'container':'video/mp4; codecs=x','url':'http://a.b/c','time':12,'volume':7,'metadata':{'title':'A\\nB'},'headers':{'Referer':'http://a','Bad':'a\\r\\nX: y','B:c':'d'}}"));
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0].mime, u"video/mp4"_s);
        QCOMPARE(items[0].start, 12);
        QCOMPARE(items[0].volume, -1); // Louder than all is no volume.
        QCOMPARE(items[0].title, u"A B"_s);
        QCOMPARE(items[0].headers, QStringList{u"Referer: http://a"_s});
        QCOMPARE(at, 0);
        QVERIFY(read(quoted("{'container':'video/mp4'}")).isEmpty());
        QVERIFY(read(quoted("{'url':'http://a.b/c'}")).isEmpty());
        items = read(quoted("{'container':'application/json','content':'{^contentType^:0,^offset^:9,^items^:[{^container^:^image/png^,^url^:^http://a/1^},{^container^:^image/png^,^url^:^http://a/2^,^showDuration^:3}]}'}"));
        QCOMPARE(items.size(), 2);
        QCOMPARE(at, 1);
        QCOMPARE(items[1].showFor, 3);
        QVERIFY(read(quoted("{'container':'application/json','content':'{^contentType^:0,^items^:[{},{^container^:^image/png^,^url^:^http://a/2^}]}'}")).isEmpty());
        QVERIFY(read(quoted("{'container':'application/json','content':'[]'}")).isEmpty());
    }

    void questions()
    {
        const auto packet = [](const QByteArray &rest, char count = 1) { return QByteArray("\0\0\0\0\0", 5) + count + QByteArray(6, 0) + rest; };
        const QByteArray name("\6_FCAST\4_tcp\5local\0", 19), kind("\0\14\0\1", 4);
        auto all = rules::readQuestions(packet(name + kind));
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].name, "_fcast._tcp.local");
        QCOMPARE(all[0].type, 12);
        // The second name points back to the end of the first.
        all = rules::readQuestions(packet(name + kind + QByteArray("\1x\xC0\x0C\0\1\0\1", 8), 2));
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[1].name, "x._fcast._tcp.local");
        // Pointing at itself, past the end, cut off, and an answer instead of a question.
        QVERIFY(rules::readQuestions(packet(QByteArray("\xC0\x0C\0\1\0\1", 6))).isEmpty());
        QVERIFY(rules::readQuestions(packet(QByteArray("\xC0\xFF\0\1\0\1", 6))).isEmpty());
        for (qsizetype size = 0; size < 12 + 19 + 4; ++size)
            QVERIFY(rules::readQuestions(packet(name + kind).first(size)).isEmpty());
        QByteArray answer = packet(name + kind);
        answer[2] = char(0x84);
        QVERIFY(rules::readQuestions(answer).isEmpty());
    }

    void found()
    {
        const QByteArray packet = rules::whereToFind(QString(80, u'ü'), "crumpet-1", QHostAddress(u"192.168.1.5"_s), 46899, 120);
        QVERIFY(packet.contains(QByteArray("\6_fcast\4_tcp\5local\0", 19)));
        QVERIFY(packet.contains("\x3E" + QString(31, u'ü').toUtf8() + "\6_fcast"));
        QVERIFY(packet.endsWith(QByteArray("\0\4\xC0\xA8\1\5", 6)));
        QVERIFY(packet.contains(QByteArray("\xB7\x33\x09" "crumpet-1\5local\0", 19)));
    }

    void envelopes()
    {
        const auto call = xml::readCall(quoted("<?xml version='1.0'?><s:Envelope xmlns:s='urn:soap'><s:Body><u:Play xmlns:u='urn:x:AVTransport:1'><InstanceID>0</InstanceID><Speed>1 &amp; 2</Speed></u:Play></s:Body></s:Envelope>"));
        QCOMPARE(call.name, u"Play"_s);
        QCOMPARE(call.service, u"urn:x:AVTransport:1"_s);
        QCOMPARE(call.with.value(u"Speed"_s), u"1 & 2"_s);
        QVERIFY(xml::readCall("<s:Envelope xmlns:s='a'><s:Body><Play>").name.isEmpty());
        QVERIFY(xml::readCall("").name.isEmpty());
        QVERIFY(xml::readCall("<!DOCTYPE x [<!ENTITY e SYSTEM \"file:///etc/passwd\">]><Envelope><Body><P><A>&e;</A></P></Body></Envelope>").with.value(u"A"_s).isEmpty());
        const auto about = xml::readAbout(QString::fromUtf8(quoted("<DIDL-Lite xmlns:dc='d' xmlns:upnp='u'><item><dc:title>Sea</dc:title><upnp:class>object.item.videoItem</upnp:class><res protocolInfo='http-get:*:video/mp4:DLNA.ORG_OP=01'>x</res></item></DIDL-Lite>")));
        QCOMPARE(about.title, u"Sea"_s);
        QCOMPARE(about.mime, u"video/mp4"_s);
    }

    /// Everything that is said is there in every language, with the same places to fill in.
    void words()
    {
        const QDir here(QStringLiteral(HERE));
        QStringList texts;
        static const QRegularExpression said(u"(?:qsTr|\\btr)\\(\"((?:[^\"\\\\]|\\\\.)*)\"\\)"_s), filled(u"%\\d"_s);
        for (const QString &name : {u"ui/Main.qml"_s, u"src/main.cpp"_s, u"src/guests.cpp"_s, u"src/stage.cpp"_s, u"src/fcast.cpp"_s, u"src/dlna.cpp"_s, u"src/player.cpp"_s}) {
            QFile file(here.filePath(name));
            QVERIFY(file.open(QFile::ReadOnly));
            for (auto all = said.globalMatch(QString::fromUtf8(file.readAll())); all.hasNext();)
                texts << all.next().captured(1);
        }
        QVERIFY(texts.size() > 25);
        QFile entry(here.filePath(u"session/io.github.oncrumpet.cast.desktop"_s));
        QVERIFY(entry.open(QFile::ReadOnly));
        const QString tile = QString::fromUtf8(entry.readAll());
        const QStringList files = QDir(here.filePath(u"words"_s)).entryList({u"*.json"_s});
        QCOMPARE(files.size(), 11);
        for (const QString &name : files) {
            QFile file(here.filePath(u"words/"_s + name));
            QVERIFY(file.open(QFile::ReadOnly));
            const QJsonObject words = QJsonDocument::fromJson(file.readAll()).object();
            const auto places = [](const QString &text) { QStringList all; for (auto one = filled.globalMatch(text); one.hasNext();) all << one.next().captured(); all.sort(); return all; };
            for (const QString &text : std::as_const(texts)) {
                QVERIFY2(!words[text].toString().isEmpty(), qPrintable(name + u": "_s + text));
                QCOMPARE(places(words[text].toString()), places(text));
            }
            QVERIFY2(tile.contains(u"\nName[%1]=%2\n"_s.arg(name.chopped(5), words[u"Cast to this TV"].toString())), qPrintable(name));
        }
    }
};
QTEST_GUILESS_MAIN(Rules)
#include "rules.moc"
