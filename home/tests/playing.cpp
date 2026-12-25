// What plays, with two stand-ins for apps. Run inside dbus-run-session.
#include "../src/playing.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QTest>

class Player : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString PlaybackStatus MEMBER status)
public:
    explicit Player(const QString &name)
        : bus(QDBusConnection::connectToBus(QDBusConnection::SessionBus, name))
    {
        if (!bus.registerObject(QStringLiteral("/org/mpris/MediaPlayer2"), this, QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSlots)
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
    int pauses = 0;
public Q_SLOTS:
    void Pause()
    {
        ++pauses;
        become(QStringLiteral("Paused"));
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
};

QTEST_GUILESS_MAIN(PlayingTest)
#include "playing.moc"
