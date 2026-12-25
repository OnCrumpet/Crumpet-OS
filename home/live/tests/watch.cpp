// What somebody does with the app, without its screens: search, pause, go away and come back. The stations
// are made here with ffmpeg, and a folder takes the place of the tuner.
#include "../src/live.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <clocale>

using namespace Qt::StringLiterals;

/// Says in the list of the station's parts that it has these captions: "d" as DVB has them, "t" as teletext.
static bool addCaptions(const QString &path, const QList<std::pair<char, QByteArray>> &captions)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite))
        return false;
    QByteArray all = file.readAll();
    const auto two = [](int value) { return QByteArray() + char(value >> 8) + char(value); };
    int changed = 0;
    for (qsizetype at = 0; at + packetSize <= all.size(); at += packetSize) {
        if ((all[at + 1] & 0x1f) != 0x10 || all[at + 2] != 0) // where ffmpeg puts it: 0x1000
            continue;
        const int size = (all[at + 6] & 15) << 8 | uchar(all[at + 7]);
        QByteArray body = all.sliced(at + 8, size - 4);
        for (int i = 0; i < captions.size(); ++i) {
            const auto &[kind, language] = captions[i];
            const QByteArray about = kind == 'd' ? "\x59\x08" + language + QByteArray("\x10\0\1\0\1", 5) : "\x56\x05" + language + "\x10\x88";
            body += '\x06' + two(0xe200 + i) + two(0xf000 | int(about.size())) + about;
        }
        QByteArray whole = '\x02' + two(0xb000 | int(body.size() + 4)) + body;
        const quint32 sum = crcOf(whole);
        whole += two(int(sum >> 16)) + two(int(sum & 0xffff));
        all.replace(at + 5, packetSize - 5, whole.leftJustified(packetSize - 5, char(0xff)));
        ++changed;
    }
    return changed && file.seek(0) && file.write(all) == all.size();
}

class WatchTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_home;
    const int m_often = qMax(7, qEnvironmentVariableIntValue("LIVE_OFTEN"));
    std::unique_ptr<Live> m_live;
    std::unique_ptr<Picture> m_picture;
    QString air() const { return m_home.filePath(u"air"_s); }
    QString guideFile() const { return m_home.filePath(u"cache/crumpet-live/guide.json"_s); }
    QVariantMap captions() const { return chosen(u"sub"_s); }
    QVariantMap chosen(const QString &kind) const
    {
        for (const QVariant &one : m_picture->property("tracks").toList())
            if (one.toMap()[u"kind"_s] == kind && one.toMap()[u"chosen"_s].toBool())
                return one.toMap();
        return {};
    }
    QString id(int at) const { return m_live->everyChannel().value(at).toMap()[u"id"_s].toString(); }
    /// For what is not to happen. A slow machine can only make it less strict.
    bool staysSilent() const { return !QTest::qWaitFor([this] { return m_live->playing(); }, 2000); }
    void open()
    {
        m_picture = std::make_unique<Picture>();
        m_picture->setProperty(u"ao"_s, u"null"_s);
        m_live = std::make_unique<Live>();
        m_live->setPicture(m_picture.get());
        m_live->receiver().patience = {250, 1000, 1500, 1500};
    }
private Q_SLOTS:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C"); // for mpv
        for (const auto &[name, folder] : {std::pair("XDG_CONFIG_HOME", "config"), {"XDG_CACHE_HOME", "cache"}, {"XDG_DATA_HOME", "data"}, {"CRUMPET_LIVE_AIR", "air"}})
            qputenv(name, QFile::encodeName(m_home.filePath(QString::fromLatin1(folder))));
        qputenv("TZ", "Europe/Berlin");
        QLocale::setDefault(QLocale(QLocale::English)); // whose captions it takes first
        QVERIFY(QDir().mkpath(air()));
        const auto station = [&](int number, const QString &name, int frequency) {
            QProcess make;
            make.start(u"ffmpeg"_s, {u"-v"_s, u"error"_s, u"-f"_s, u"lavfi"_s, u"-i"_s, u"sine=%1"_s.arg(200 * number), u"-t"_s, u"40"_s, u"-map"_s, u"0"_s, u"-map"_s, u"0"_s, u"-metadata:s:a"_s, u"language=eng"_s, u"-disposition:a:1"_s, u"visual_impaired"_s, u"-c:a"_s, u"mp2"_s, u"-f"_s, u"mpegts"_s,
                u"-mpegts_service_id"_s, QString::number(number), u"-mpegts_transport_stream_id"_s, QString::number(number), u"-mpegts_service_type"_s, u"digital_radio"_s,
                u"-metadata"_s, u"service_name="_s + name, air() + u"/DVBT-%1.ts"_s.arg(frequency * 1000000)});
            QVERIFY2(make.waitForFinished() && make.exitCode() == 0, make.readAllStandardError().constData());
        };
        station(1, u"Harbour"_s, 474);
        station(2, u"North"_s, 482);
        QVERIFY(addCaptions(air() + u"/DVBT-474000000.ts"_s, {{'d', "eng"}, {'d', "ger"}}));
        QVERIFY(addCaptions(air() + u"/DVBT-482000000.ts"_s, {{'t', "ger"}, {'d', "ger"}, {'d', "eng"}}));
        open();
    }
    void cleanupTestCase()
    {
        m_live.reset();
        m_picture.reset();
    }

    void timesAreWrittenAsOnTheHomeScreen()
    {
        const double evening = QDateTime(QDate(2026, 12, 25), QTime(18, 5)).toSecsSinceEpoch();
        const QString file = m_home.filePath(u"config/crumpet-home/settings.conf"_s);
        const auto back = qScopeGuard([&] {
            QLocale::setDefault(QLocale(QLocale::English));
            QFile::remove(file);
        });
        const auto said = [&](QLocale::Language language, QLocale::Territory country) {
            QLocale::setDefault(QLocale(language, country));
            return m_live->clock(evening).replace(QChar(0x202f), u' '); // the narrow space of some languages
        };
        // Nothing was chosen: as the language has it.
        QCOMPARE(said(QLocale::English, QLocale::UnitedStates), u"6:05 PM"_s);
        QCOMPARE(said(QLocale::German, QLocale::Germany), u"18:05"_s);
        for (const bool half : {true, false}) {
            QSettings(file, QSettings::IniFormat).setValue("half-days", half);
            QCOMPARE(said(QLocale::English, QLocale::UnitedStates), half ? u"6:05 PM"_s : u"18:05"_s);
            QCOMPARE(said(QLocale::German, QLocale::Germany), half ? u"6:05 PM"_s : u"18:05"_s);
        }
        // It is chosen on the home screen, so whoever comes back sees all times written anew.
        QSignalSpy news(m_live.get(), &Live::newsChanged);
        m_live->leave();
        m_live->comeBack();
        QCOMPARE(news.size(), 1);
    }

    void aSearchThatEndsWhileSomebodyIsElsewhere()
    {
        QSignalSpy searched(m_live.get(), &Live::searched);
        m_live->search(false);
        m_live->leave();
        QTRY_VERIFY_WITH_TIMEOUT(!searched.isEmpty(), 60000);
        QVERIFY(searched[0][0].toBool());
        QCOMPARE(m_live->everyChannel().size(), 2);
        m_live->begin(); // as the screen does then
        QVERIFY(staysSilent());
        m_live->comeBack();
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        QCOMPARE(m_live->title(), u"Harbour"_s);
    }
    void theGuideThatWasFetchedMeanwhile()
    {
        m_live->leave();
        QVERIFY(!m_live->playing());
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        const auto write = [&](const QString &title) {
            QVERIFY(QDir().mkpath(QFileInfo(guideFile()).path()));
            QTest::qSleep(20); // Files know their time to a few milliseconds.
            QFile file(guideFile());
            QVERIFY(file.open(QIODevice::WriteOnly));
            QJsonArray list;
            list.append(QJsonArray{now - 60, 3600, title, QString()});
            file.write(QJsonDocument(QJsonObject{{id(1), list}}).toJson());
        };
        write(u"Snow"_s);
        const auto on = [&] { return m_live->nowAndNext(id(1)).value(0).toMap()[u"title"_s].toString(); };
        m_live->comeBack();
        QCOMPARE(on(), u"Snow"_s);
        // Nor is it lost when this app writes its own.
        write(u"Rain"_s);
        m_live->stop();
        QVERIFY(!m_live->started());
        QCOMPARE(on(), u"Rain"_s);
        QFile file(guideFile());
        QVERIFY(file.open(QIODevice::ReadOnly) && file.readAll().contains("Rain"));
    }
    void aPauseThatSomebodyForgot()
    {
        m_live->watch(0);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        m_live->pause(true);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->property("behind").toInt() > 1, 20000); // It goes on being received.
        QVERIFY(m_live->property("paused").toBool() && !m_live->resting());
        m_live->patience = 0;
        QTRY_VERIFY_WITH_TIMEOUT(m_live->resting(), 20000);
        QVERIFY(!m_live->started());
        m_live->patience = 1800;
        // Coming back from elsewhere does not end a pause that somebody wanted. Asking for it does.
        m_live->leave();
        m_live->comeBack();
        QVERIFY(m_live->resting());
        m_live->pause(false);
        QVERIFY(!m_live->resting());
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        QCOMPARE(m_live->property("behind").toInt(), 0);
    }
    void elsewhereForLong()
    {
        m_live->leave();
        m_live->pause(false); // from the home screen
        QVERIFY(staysSilent());
        m_live->comeBack();
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        m_live->leave();
        m_live->patience = 0;
        QTRY_VERIFY_WITH_TIMEOUT(m_live->resting(), 20000);
        m_live->patience = 1800;
        m_live->pause(false);
        QVERIFY(staysSilent());
        m_live->comeBack();
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        QCOMPARE(m_live->property("behind").toInt(), 0);
    }
    void pausedBeforeAnythingWasThere()
    {
        m_live->watch(1);
        QVERIFY(!m_live->started());
        m_live->pause(true); // The TV is being turned off.
        QVERIFY(staysSilent());
        m_live->pause(false);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        // The same, and then to the home screen and back.
        m_live->watch(0);
        m_live->pause(true);
        m_live->leave();
        m_live->comeBack();
        QVERIFY(staysSilent());
        QVERIFY(m_live->resting());
    }
    void theHomeScreenAndBackWhileFindingChannels()
    {
        m_live->pause(false);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        m_live->stop(); // as the screen for finding channels does
        m_live->leave();
        m_live->comeBack();
        m_live->step(1); // as another program can ask
        QVERIFY(staysSilent());
    }
    void lookingTwiceWithoutATuner()
    {
        // Ends the search as its screen does, which waits to be told.
        const auto ending = connect(m_live.get(), &Live::troubleChanged, this, [this] {
            if (m_live->property("searching").toBool() && !m_live->property("trouble").toString().isEmpty())
                m_live->stopSearch();
        });
        QVERIFY(QDir().rename(air(), air() + u"-away"_s));
        const auto back = qScopeGuard([&] {
            disconnect(ending);
            m_live->stopSearch();
            QDir().rename(air() + u"-away"_s, air());
        });
        for (int i = 1; i <= 2; ++i) {
            m_live->search(false);
            QTRY_VERIFY2_WITH_TIMEOUT(!m_live->property("searching").toBool(), qPrintable(QString::number(i)), 5000);
            QCOMPARE(m_live->property("trouble").toString(), u"tuner"_s);
        }
    }
    void turnedOffWhileFindingChannels()
    {
        QSignalSpy searched(m_live.get(), &Live::searched);
        m_live->search(false);
        m_live->step(1); // Somebody presses "next" elsewhere, which must not end the search.
        m_live->pause(true);
        QTRY_VERIFY_WITH_TIMEOUT(!searched.isEmpty(), 60000);
        m_live->begin();
        QVERIFY(staysSilent());
        QVERIFY(m_live->resting());
        m_live->pause(false);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
    }
    void captionsStayOn()
    {
        m_live->watch(0);
        const auto offered = [this] {
            int count = 0;
            for (const QVariant &one : m_picture->property("tracks").toList())
                count += one.toMap()[u"kind"_s] == "sub"_L1;
            return count;
        };
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing() && offered() == 2, 20000);
        QVERIFY(captions().isEmpty());
        m_picture->choose(u"sub"_s, 1);
        QTRY_VERIFY_WITH_TIMEOUT(!captions().isEmpty(), 20000);
        // The same for the sound that tells what is to be seen, for whoever cannot see it.
        QVERIFY(!chosen(u"audio"_s)[u"described"_s].toBool());
        m_picture->choose(u"audio"_s, 2);
        QTRY_VERIFY_WITH_TIMEOUT(chosen(u"audio"_s)[u"described"_s].toBool(), 20000);
        // Many times, as it once went wrong with one change in ten. Whoever works on it does it more often.
        for (int i = 1; i <= m_often * 2; ++i) {
            m_live->watch(i % 2);
            QTRY_VERIFY_WITH_TIMEOUT(!m_live->playing(), 20000);
            QTRY_VERIFY2_WITH_TIMEOUT(m_live->playing() && !captions().isEmpty(), qPrintable(u"change %1"_s.arg(i)), 5000);
            QCOMPARE(captions()[u"code"_s].toString(), u"eng"_s);
            QTRY_VERIFY2_WITH_TIMEOUT(chosen(u"audio"_s)[u"described"_s].toBool(), qPrintable(u"change %1"_s.arg(i)), 5000);
        }
        QCOMPARE(offered(), 2);
        // Turned off, they stay off.
        m_picture->choose(u"sub"_s, 0);
        m_picture->choose(u"audio"_s, 1);
        QTRY_VERIFY_WITH_TIMEOUT(captions().isEmpty(), 20000);
        m_live->watch(1);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing() && offered() == 2, 20000);
        QVERIFY(!QTest::qWaitFor([this] { return !captions().isEmpty(); }, 1500));
    }
    void aPauseRightAfterAnotherChannel()
    {
        for (int i = 1; i <= m_often; ++i) {
            // One that had only just begun, and is let go of.
            m_live->watch(i % 2);
            QTest::qWait(i % 4 * 3);
            QTest::qSleep(4); // This program is busy, and hears late what mpv says.
            m_live->stop();
            m_live->watch(0);
            QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
            m_live->pause(true);
            // What the channel before still had to say must not end it.
            QVERIFY2(!QTest::qWaitFor([this] { return !m_live->property("paused").toBool(); }, 700), qPrintable(QString::number(i)));
        }
        m_live->pause(false);
    }
    void aChannelThatCannotBePlayed()
    {
        // As if the stations sent sound of a kind that is not on the list.
        const auto knows = [this](const QVariant &list) {
            for (const auto &where : {u"demuxer-lavf-o"_s, u"vd-lavc-o"_s, u"ad-lavc-o"_s})
                m_picture->setProperty(where, list);
        };
        const QVariant all = m_picture->getProperty(u"demuxer-lavf-o"_s);
        QVERIFY(all.toMap()[u"codec_whitelist"_s].toString().contains("mp2"_L1));
        const auto back = qScopeGuard([&] { knows(all); });
        const auto trouble = [this] { return m_live->property("trouble").toString(); };
        m_live->watch(0);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        QVERIFY(!m_live->failing());
        knows(QVariantMap{{u"codec_whitelist"_s, u"h264"_s}});
        m_live->watch(1);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->failing(), 20000);
        QCOMPARE(trouble(), QString()); // Once can be a hole.
        QTRY_COMPARE_WITH_TIMEOUT(trouble(), u"unplayable"_s, 20000);
        QVERIFY(!m_live->playing());
        // The next channel starts afresh.
        m_live->watch(0);
        QCOMPARE(trouble(), QString());
        QVERIFY(!m_live->failing());
        QTRY_COMPARE_WITH_TIMEOUT(trouble(), u"unplayable"_s, 20000);
        // Paused, it is not tried, or it would begin by itself. Going on tries it at once.
        m_live->pause(true);
        knows(all);
        QVERIFY(!QTest::qWaitFor([this] { return !m_live->property("paused").toBool(); }, 4000));
        knows(QVariantMap{{u"codec_whitelist"_s, u"h264"_s}});
        m_live->pause(false);
        QVERIFY(!m_live->property("paused").toBool());
        QVERIFY(staysSilent());
        // One try follows another, however often somebody presses.
        QSignalSpy ended(m_picture.get(), &Picture::ended);
        for (int i = 0; i < 8; ++i)
            m_live->pause(i % 2 == 0);
        QTRY_VERIFY_WITH_TIMEOUT(!ended.isEmpty(), 20000);
        QTest::qWait(500);
        ended.clear();
        QTest::qWait(7000);
        QVERIFY2(ended.size() <= 3, qPrintable(QString::number(ended.size())));
        // It goes on by itself once there is something that can be played.
        knows(all);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        QCOMPARE(trouble(), QString());
        QVERIFY(!m_live->failing());
    }
    void puttingAwayWhatIsOn()
    {
        m_live->watch(0);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        const QString first = id(0), second = id(1);
        m_live->setAway(first, true);
        QTRY_COMPARE_WITH_TIMEOUT(m_live->title().section(u' ', 0, 0), u"North"_s, 20000);
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
        m_live->setAway(second, true);
        QVERIFY(!m_live->started());
        QCOMPARE(m_live->property("channels").toList().size(), 0);
        QCOMPARE(m_live->everyChannel().size(), 2);
        m_live->setAway(first, false);
        m_live->begin();
        QTRY_VERIFY_WITH_TIMEOUT(m_live->playing(), 20000);
    }
};
QTEST_MAIN(WatchTest)
#include "watch.moc"
