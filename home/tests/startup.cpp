// The sound when the device starts: that it comes once, at the right moment, and leaves in peace.
// No sound server is asked here, so none has to be there.
#include "../src/startup.h"
#include <QDir>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <csignal>
#include <sys/resource.h>

using namespace std::chrono_literals;

/// Plays into the void, and only when the test asks for it.
class Heard : public Startup
{
public:
    using Startup::Startup, Startup::over, Startup::ends, Startup::m_patience;
    int opened = 0;
    /// Whether anything was to be heard in the next frames.
    bool hears(int frames)
    {
        std::vector<qint16> sound(size_t(frames) * 2);
        more = m_once->give(sound.data(), frames);
        return std::any_of(sound.begin(), sound.end(), [](qint16 one) { return one != 0; });
    }
    bool more = true;

protected:
    void openLoop() override { ++opened; }
};

class StartupTest : public QObject
{
    Q_OBJECT
    const QString m_file = QStringLiteral(HOME_DIR "/startup/startup.ogg");
    QTemporaryDir m_settings;
    static constexpr int block = 960; // A fiftieth of a second.
    /// All that is still given, up to a minute of it.
    static std::vector<qint16> rest(Once &once)
    {
        std::vector<qint16> all;
        bool more = true;
        for (int i = 0; more && i < 3000; ++i) {
            all.resize(all.size() + 2 * block);
            more = once.give(all.data() + all.size() - 2 * block, block);
        }
        return all;
    }
    static bool silent(const qint16 *from, const qint16 *to) { return std::all_of(from, to, [](qint16 one) { return one == 0; }); }

private Q_SLOTS:
    void initTestCase()
    {
        // Settings of its own, and no sound server even where one runs.
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_settings.path());
        qputenv("PULSE_SERVER", "unix:/nowhere/at/all");
        qputenv("XDG_STATE_HOME", QFile::encodeName(m_settings.filePath(QStringLiteral("state"))));
    }
    void init()
    {
        QSettings(QStringLiteral("crumpet-home"), QStringLiteral("settings")).clear();
        QDir(m_settings.filePath(QStringLiteral("state"))).removeRecursively();
    }

    void silenceFirstAndThenAllOfIt()
    {
        Once once(std::vector<qint16>(2 * 5000, 1000));
        const auto all = rest(once);
        const auto start = all.begin() + 2 * Once::before, end = start + 2 * 5000;
        QVERIFY(all.end() >= end);
        QVERIFY(silent(all.data(), &*start));
        QVERIFY(std::all_of(start, end, [](qint16 one) { return one == 1000; }));
        QVERIFY(silent(&*end, all.data() + all.size()));
        QVERIFY(all.end() - end < 2 * block);
    }
    void leavingFades()
    {
        Once once(std::vector<qint16>(2 * 5 * Once::rate, 10000));
        std::vector<qint16> heard(2 * (Once::before + Once::rate));
        QVERIFY(once.give(heard.data(), int(heard.size() / 2)));
        QCOMPARE(heard.back(), 10000);
        once.leave();
        const auto last = rest(once);
        QVERIFY(last.size() >= 2 * size_t(Once::fade));
        QVERIFY(last.size() < 2 * size_t(Once::fade + block));
        QVERIFY(last.front() > 9900);
        for (size_t i = 2; i < last.size(); ++i)
            QVERIFY(last[i] <= last[i - 2]);
        QCOMPARE(last.back(), 0);
    }
    void leavingBeforeItBeganIsSilence()
    {
        Once once(std::vector<qint16>(2 * 5000, 1000));
        std::vector<qint16> heard(2 * block);
        QVERIFY(once.give(heard.data(), block));
        once.leave();
        const auto last = rest(once);
        QCOMPARE(last.size(), size_t(2 * block));
        QVERIFY(silent(last.data(), last.data() + last.size()));
    }

    void onceForEachStartOfTheDevice()
    {
        QVERIFY(Startup(m_file, "one").able());
        // This program started again.
        QVERIFY(!Startup(m_file, "one").ringing());
        QVERIFY(Startup(m_file, "two").ringing());
        QVERIFY(!Startup(m_file, "two").ringing());
    }
    void whatCannotBeWrittenDownIsNotPlayed()
    {
        // No file may grow, which is as good as a full disk: the folder can be made, the file stays empty.
        std::signal(SIGXFSZ, SIG_IGN);
        rlimit before;
        QCOMPARE(getrlimit(RLIMIT_FSIZE, &before), 0);
        const rlimit none{0, before.rlim_max};
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &none), 0);
        const bool plays = Startup(m_file, "one").ringing();
        QCOMPARE(setrlimit(RLIMIT_FSIZE, &before), 0);
        QVERIFY(!plays);
        QVERIFY(Startup(m_file, "one").ringing());
    }
    void anAppThatOpensMakesItFade()
    {
        Heard heard(m_file, "one", 1h);
        QCOMPARE(heard.opened, 0);
        heard.setFits(true);
        QCOMPARE(heard.opened, 1);
        // It does not take for ever, even if the sound server never answers.
        QVERIFY(heard.m_patience.isActive());
        QVERIFY(heard.m_patience.remainingTime() < 60000);
        QVERIFY(heard.hears(Once::before + Once::rate));
        heard.setFits(false);
        QVERIFY(heard.ringing());
        heard.hears(Once::fade + block);
        QVERIFY(!heard.more);
        heard.over();
        QVERIFY(!heard.ringing());
        heard.setFits(true);
        QCOMPARE(heard.opened, 1);
    }
    void turningItOffMakesItFade()
    {
        Heard heard(m_file, "one", 1h);
        heard.setFits(true);
        QVERIFY(heard.hears(Once::before + Once::rate));
        heard.setOn(false);
        heard.hears(Once::fade + block);
        QVERIFY(!heard.more);
        // Off in the silence, and then an app opens: that does not bring it back.
        Startup(m_file, "one").setOn(true);
        Heard early(m_file, "two", 1h);
        early.setFits(true);
        early.setOn(false);
        early.setFits(false);
        early.setFits(true);
        QCOMPARE(early.opened, 1);
    }
    void beforeItsFirstNoteItWaitsAgain()
    {
        Heard heard(m_file, "one", 1h);
        heard.setFits(true);
        QVERIFY(!heard.hears(Once::rate));
        heard.setFits(false);
        QVERIFY(heard.ringing());
        // As long as it had left, not as long as playing takes.
        QVERIFY(heard.m_patience.remainingTime() > 60000);
        heard.setFits(true);
        QCOMPARE(heard.opened, 2);
        // The whole of it, with the silence.
        QVERIFY(!heard.hears(Once::before));
        QVERIFY(heard.hears(Once::rate));
        QVERIFY(heard.more);
    }
    void waitingAgainIsNotLonger()
    {
        Heard heard(m_file, "one", 300ms);
        heard.setFits(true);
        heard.setFits(false);
        // Timers may be a little off, but playing would take over ten seconds.
        QVERIFY(heard.m_patience.remainingTime() < 5000);
        QTRY_VERIFY(!heard.ringing());
    }
    void anEarlierTryDoesNotEndTheNext()
    {
        Heard heard(m_file, "one", 1h);
        heard.setFits(true);
        heard.ends();
        heard.setFits(false);
        QCoreApplication::processEvents();
        QVERIFY(heard.ringing());
        heard.setFits(true);
        heard.ends();
        QTRY_VERIFY(!heard.ringing());
    }
    void itWaitsForItsMoment()
    {
        Startup startup(m_file, "one", 1h);
        QVERIFY(startup.ringing());
        QTest::qWait(50);
        QVERIFY(startup.ringing());
        // Nobody answers for the sound, and the music may have the room.
        QSignalSpy changed(&startup, &Startup::changed);
        startup.setFits(true);
        QTRY_VERIFY(!startup.ringing());
        QVERIFY(!changed.empty());
        startup.setFits(false);
        startup.setFits(true);
        QVERIFY(!startup.ringing());
    }
    void tooLateIsNotAtAll()
    {
        Startup startup(m_file, "one", 20ms);
        QVERIFY(startup.ringing());
        QTRY_VERIFY(!startup.ringing());
        startup.setFits(true);
        QVERIFY(!startup.ringing());
    }
    void whoeverTurnedItOffHearsNothing()
    {
        Startup(m_file, "one").setOn(false);
        QVERIFY(!Startup(m_file, "two").ringing());
        // Turned on again, it comes with the next start, not in the middle of the evening.
        Startup(m_file, "two").setOn(true);
        QVERIFY(!Startup(m_file, "two").ringing());
        Startup startup(m_file, "three", 1h);
        QVERIFY(startup.ringing());
        startup.setOn(false);
        QVERIFY(!startup.ringing());
    }
    void withoutAFileOrAStartThereIsNothingToWaitFor()
    {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("missing or damaged")));
        const Startup none(QStringLiteral("/nowhere.ogg"), "one");
        QVERIFY(!none.able());
        QVERIFY(!none.ringing());
        QVERIFY(!Startup(m_file, QByteArray()).ringing());
    }
    void thisDeviceTellsItsStarts()
    {
        QCOMPARE(Startup::thisBoot().size(), 36);
        QCOMPARE(Startup::thisBoot(), Startup::thisBoot());
    }
};
QTEST_GUILESS_MAIN(StartupTest)
#include "startup.moc"
