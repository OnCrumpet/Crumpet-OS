// What plays, with two stand-ins for apps. Run inside dbus-run-session.
#include "../src/playing.h"
#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QSignalSpy>
#include <QTest>

/// What an app says about itself.
class About : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(QString Identity MEMBER name)
    Q_PROPERTY(QString DesktopEntry MEMBER name)
public:
    About(const QString &name, QObject *parent)
        : QDBusAbstractAdaptor(parent)
        , name(name)
    {
    }
    QString name;
};

class Player : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus MEMBER status)
public:
    explicit Player(const QString &name)
        : bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, name))
    {
        new About(name, this);
        if (!bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this, QDBusConnection::ExportAdaptors | QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots)
            || !bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.") + name))
            qFatal("no bus");
    }
    void become(const QString &now)
    {
        status = now;
        auto news = QDBusMessage::createSignal(QStringLiteral("/org/mpris/MediaPlayer2"), QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
        news << QStringLiteral("org.mpris.MediaPlayer2.Player") << QVariantMap{{QStringLiteral("PlaybackStatus"), now}} << QStringList();
        bus.send(news);
    }
    QDBusConnection bus;
    QString status = QStringLiteral("Stopped");
    int pauses = 0, plays = 0;
public Q_SLOTS:
    void Play()
    {
        ++plays;
        become(QStringLiteral("Playing"));
    }
    void Pause()
    {
        ++pauses;
        become(QStringLiteral("Paused"));
    }
    void PlayPause()
    {
        if (status == QStringLiteral("Playing"))
            Pause();
        else
            Play();
    }
};

class PlayingTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void onlyOnePlays()
    {
        const QString plays = QStringLiteral("Playing"), stopped = QStringLiteral("Stopped");
        Player radio(QStringLiteral("radio")), film(QStringLiteral("film"));
        // Both did already when the home screen came: which one is wanted, nobody knows.
        radio.status = film.status = plays;
        Playing playing;
        QTRY_VERIFY(playing.plays());
        film.become(stopped);
        QCOMPARE(radio.pauses + film.pauses, 0);
        // That only holds for its first moments, so the film begins until it is noticed.
        for (int i = 0; i < 40 && !radio.pauses; ++i) {
            film.become(stopped);
            QTest::qWait(250);
            film.become(plays);
            QTest::qWait(250);
        }
        QCOMPARE(radio.pauses, 1);
        QCOMPARE(film.pauses, 0);
        // Going on with the radio is a choice as well.
        QTRY_VERIFY(playing.plays());
        for (int i = 0; i < 40 && !film.pauses; ++i) {
            radio.become(QStringLiteral("Paused"));
            QTest::qWait(250);
            radio.become(plays);
            QTest::qWait(250);
        }
        QCOMPARE(film.pauses, 1);
        QCOMPARE(radio.pauses, 1);
        QCOMPARE(radio.status, plays);
    }
    // The small second picture is the one that may play beside the large one.
    void theSmallPictureGoesOn()
    {
        const QString plays = QStringLiteral("Playing"), paused = QStringLiteral("Paused");
        Player hives(QStringLiteral("hives")), film(QStringLiteral("film")), radio(QStringLiteral("radio"));
        hives.status = plays;
        Playing playing;
        QTRY_COMPARE(playing.property("now").toMap().value(QStringLiteral("id")).toString(), QStringLiteral("hives"));
        const Whose small{QStringLiteral("hives"), {}};
        playing.setSmall(small);
        // It is not what the buttons for the large one are about.
        QVERIFY(playing.property("now").toMap().isEmpty());
        QVERIFY(!playing.plays());
        QVERIFY(playing.property("any").toBool());
        QTest::qWait(3200); // What plays in its first moments stops nothing.
        film.become(plays);
        QTRY_VERIFY(playing.plays());
        // The one that has to stop shows that the others were looked at.
        radio.become(plays);
        QTRY_COMPARE(film.pauses, 1);
        QCOMPARE(hives.pauses, 0);
        // And the other way round: the small one begins, and the large one goes on.
        hives.become(paused);
        QTRY_VERIFY(!playing.playsFor(small));
        playing.goOn(small);
        QTRY_VERIFY(playing.playsFor(small));
        QCOMPARE(hives.plays, 1);
        // An app may stop by itself a moment later, since it lost the front. Once that is not what anybody wants.
        hives.become(paused);
        QTRY_COMPARE(hives.plays, 2);
        QTRY_VERIFY(playing.playsFor(small));
        hives.become(paused);
        QTRY_VERIFY(!playing.playsFor(small));
        QTest::qWait(300);
        QCOMPARE(hives.plays, 2);
        // Nor is it when somebody stopped it here.
        playing.goOn(small);
        QTRY_VERIFY(playing.playsFor(small));
        playing.toggleSmall();
        QTRY_COMPARE(hives.pauses, 1);
        QTRY_VERIFY(!playing.playsFor(small));
        QTest::qWait(300);
        QCOMPARE(hives.plays, 3);
        // Nor when all are to rest, as when the TV is handed over: it is paused from outside then.
        playing.goOn(small);
        QTRY_VERIFY(playing.playsFor(small));
        playing.rest();
        hives.become(paused);
        QTRY_VERIFY(!playing.playsFor(small));
        QTest::qWait(300);
        QCOMPARE(hives.plays, 4);
        // And once is once, also when it was asked for twice.
        playing.goOn(small);
        QTRY_VERIFY(playing.playsFor(small));
        playing.goOn(small);
        hives.become(paused);
        QTRY_COMPARE(hives.plays, 6);
        QTRY_VERIFY(playing.playsFor(small));
        hives.become(paused);
        QTRY_VERIFY(!playing.playsFor(small));
        QTest::qWait(300);
        QCOMPARE(hives.plays, 6);
        playing.goOn(small);
        QTRY_VERIFY(playing.playsFor(small));
        film.become(plays);
        QTRY_COMPARE(radio.pauses, 1);
        QCOMPARE(hives.pauses, 1);
        QCOMPARE(film.pauses, 1);
        // It is large again, and then only it plays.
        playing.setSmall({});
        playing.letOnly(small);
        QTRY_COMPARE(film.pauses, 2);
        QCOMPARE(hives.pauses, 1);
        // Or it is put away, as when a child comes.
        playing.stop(small);
        QTRY_COMPARE(hives.pauses, 2);
    }
    // Two change places, and the radio played behind both.
    void whatPlaysBehindStops()
    {
        const QString plays = QStringLiteral("Playing");
        Player hives(QStringLiteral("hives")), film(QStringLiteral("film")), radio(QStringLiteral("radio"));
        hives.status = film.status = radio.status = plays;
        Playing playing;
        const Whose small{QStringLiteral("hives"), {}}, large{QStringLiteral("film"), {}};
        QTRY_VERIFY(playing.playsFor(small) && playing.playsFor(large) && playing.playsFor({QStringLiteral("radio"), {}}));
        playing.setSmall(small);
        playing.letOnly(large);
        QTRY_COMPARE(radio.pauses, 1);
        QTest::qWait(300);
        QCOMPARE(hives.pauses, 0);
        QCOMPARE(film.pauses, 0);
    }
    // Messages wait while somebody watches, and not because the radio plays behind an app.
    void aFilmIsWhatPlaysInFront()
    {
        const QString plays = QStringLiteral("Playing");
        Player film(QStringLiteral("film"));
        film.status = plays;
        Playing playing;
        QTRY_VERIFY(playing.plays());
        QVERIFY(!playing.property("inFront").toBool());
        QSignalSpy changes(&playing, &Playing::changed);
        playing.setFront({QStringLiteral("letters"), {}});
        QVERIFY(!playing.property("inFront").toBool());
        playing.setFront({QStringLiteral("film"), {}});
        QVERIFY(playing.property("inFront").toBool());
        QCOMPARE(changes.size(), 1);
        film.become(QStringLiteral("Paused"));
        QTRY_VERIFY(!playing.property("inFront").toBool());
        film.become(plays);
        QTRY_VERIFY(playing.property("inFront").toBool());
        playing.setFront({});
        QVERIFY(!playing.property("inFront").toBool());
    }
    // The sound of a browser comes from another program than its window.
    void whoseItIs()
    {
        const QString browser = QStringLiteral("app-io.github.oncrumpet.browser@a1.service");
        QCOMPARE(Whose::unitIn(QStringLiteral("0::/user.slice/user-1000.slice/user@1000.service/app.slice/") + browser + QStringLiteral("\n")), browser);
        QCOMPARE(Whose::unitIn(QStringLiteral("0::/user.slice/user-1000.slice/user@1000.service/app.slice/app-flatpak-org.videolan.VLC-12.scope/below\n")), QStringLiteral("app-flatpak-org.videolan.VLC-12.scope"));
        // The home screen, the system, and app.slice alone are no app.
        QCOMPARE(Whose::unitIn(QStringLiteral("0::/user.slice/user-1000.slice/session-2.scope\n")), QString());
        QCOMPARE(Whose::unitIn(QStringLiteral("0::/\n")), QString());
        QCOMPARE(Whose::unitIn({}), QString());
        const Whose one{QStringLiteral("a"), browser}, nameless{{}, {}};
        QVERIFY(one.has(QStringLiteral("a"), {}));
        QVERIFY(one.has({}, browser));
        QVERIFY(!one.has(QStringLiteral("b"), QStringLiteral("app-b.scope")));
        // Two that nothing is known about are not the same one.
        QVERIFY(!nameless.has({}, {}));
        QVERIFY(!one.has({}, {}));
    }
};

QTEST_GUILESS_MAIN(PlayingTest)
#include "playing.moc"
