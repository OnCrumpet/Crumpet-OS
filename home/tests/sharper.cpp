// "Sharper video" with a stand-in for KWin. Run inside dbus-run-session.
#include "../src/sharper.h"
#include <QDBusConnection>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class Effects : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Effects")
public:
    bool supported = true, starts = true, runs = false;
    int again = 0, asked = 0;
public Q_SLOTS:
    bool isEffectSupported(const QString &name) { return supported && name == QLatin1String("crumpet_upscaler"); }
    bool isEffectLoaded(const QString &)
    {
        ++asked;
        return runs;
    }
    // As KWin does, it says no when it runs already.
    bool loadEffect(const QString &)
    {
        const bool did = starts && !runs;
        runs = runs || starts;
        return did;
    }
    void unloadEffect(const QString &) { runs = false; }
    void reconfigureEffect(const QString &) { ++again; }
};

class Upscaler : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.Upscaler")
public:
    QString says;
public Q_SLOTS:
    QString state() { return says; }
};

class SharperTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_place;
    // KWin is another program, so it gets a connection of its own.
    QDBusConnection m_bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("kwin"));
    Effects m_effects;
    Upscaler m_upscaler;
    QByteArray kwinrc()
    {
        QFile file(m_place.filePath(QStringLiteral("kwinrc")));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
private Q_SLOTS:
    void initTestCase()
    {
        qputenv("XDG_CONFIG_HOME", m_place.path().toUtf8());
        QVERIFY(m_bus.registerObject(QStringLiteral("/Effects"), &m_effects, QDBusConnection::ExportAllSlots));
        QVERIFY(m_bus.registerObject(QStringLiteral("/Upscaler"), &m_upscaler, QDBusConnection::ExportAllSlots));
        QVERIFY(m_bus.registerService(QStringLiteral("org.kde.KWin")));
    }
    void isOfferedWhereItWorks()
    {
        Sharper sharper;
        QTRY_VERIFY(sharper.property("able").toBool());
        m_effects.supported = false;
        sharper.look();
        QTRY_VERIFY(!sharper.property("able").toBool());
        m_effects.supported = true;
    }
    void switchesOnAndOff()
    {
        m_upscaler.says = QStringLiteral(R"({"broken":false,"filter":"anime4k","tooSlow":false,"video":true})");
        Sharper sharper;
        QVERIFY(!sharper.on());
        sharper.setOn(true);
        QTRY_VERIFY(m_effects.runs);
        QTRY_COMPARE(sharper.property("did").toString(), QStringLiteral("anime4k"));
        QVERIFY(kwinrc().contains("crumpet_upscalerEnabled=true"));
        sharper.setCompares(true);
        QTRY_COMPARE(m_effects.again, 1);
        QVERIFY(kwinrc().contains("SideBySide=true"));
        sharper.setOn(false);
        QTRY_VERIFY(!m_effects.runs);
        QVERIFY(!Sharper().on());
        QCOMPARE(sharper.property("did").toString(), QString());
    }
    void runsAlready()
    {
        m_effects.runs = true;
        Sharper sharper;
        QSignalSpy failed(&sharper, &Sharper::couldNot);
        sharper.setOn(true);
        QTRY_VERIFY(!sharper.property("did").toString().isEmpty());
        QVERIFY(sharper.on());
        QCOMPARE(failed.count(), 0);
        sharper.setOn(false);
        QTRY_VERIFY(!m_effects.runs);
    }
    void pressedTwiceAtOnce()
    {
        // It cannot start, but by the time KWin says so it is not wanted any more.
        Sharper sharper;
        QTRY_VERIFY(sharper.property("able").toBool());
        QSignalSpy failed(&sharper, &Sharper::couldNot);
        m_effects.starts = false;
        const int before = m_effects.asked;
        sharper.setOn(true);
        sharper.setOn(false);
        QTRY_COMPARE(m_effects.asked, before + 1);
        // The answer is on its way behind this one.
        m_effects.supported = false;
        sharper.look();
        QTRY_VERIFY(!sharper.property("able").toBool());
        m_effects.supported = m_effects.starts = true;
        QCOMPARE(failed.count(), 0);
        QVERIFY(!sharper.on());
    }
    void isOffAgainWhenItCannotStart()
    {
        m_effects.starts = false;
        Sharper sharper;
        QSignalSpy failed(&sharper, &Sharper::couldNot);
        sharper.setOn(true);
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(!sharper.on());
        QVERIFY(!kwinrc().contains("crumpet_upscalerEnabled=true"));
        m_effects.starts = true;
    }
    void saysWhenItCannotBeKept()
    {
        Sharper sharper;
        QSignalSpy full(&sharper, &Sharper::couldNotKeep);
        // Nothing can be written into a folder that is a file. (Without rights to write, root still could.)
        const QTemporaryDir other;
        QFile file(other.filePath(QStringLiteral("file")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        qputenv("XDG_CONFIG_HOME", file.fileName().toUtf8());
        sharper.setOn(true);
        sharper.setCompares(true);
        qputenv("XDG_CONFIG_HOME", m_place.path().toUtf8());
        QCOMPARE(full.count(), 2);
        QVERIFY(!sharper.on());
        QVERIFY(!m_effects.runs);
        // Switching off has to work all the same: the device may be hot. ($i makes KConfig keep what is there.)
        QFile kept(m_place.filePath(QStringLiteral("kwinrc")));
        QVERIFY(kept.open(QIODevice::WriteOnly));
        kept.write("[Plugins][$i]\ncrumpet_upscalerEnabled=true\n");
        kept.close();
        sharper.look();
        QVERIFY(sharper.on());
        m_effects.runs = true;
        sharper.setOn(false);
        QCOMPARE(full.count(), 3);
        QTRY_VERIFY(!m_effects.runs);
        sharper.look();
        QVERIFY(!sharper.on());
        // And on again, as the file says so already.
        sharper.setOn(true);
        QTRY_VERIFY(m_effects.runs);
        QVERIFY(sharper.on());
        QCOMPARE(full.count(), 3);
        QVERIFY(kept.remove());
        sharper.setOn(false);
        QTRY_VERIFY(!m_effects.runs);
        // What another program chooses after that is seen again.
        QVERIFY(kept.open(QIODevice::WriteOnly));
        kept.write("[Plugins]\ncrumpet_upscalerEnabled=true\n");
        kept.close();
        sharper.look();
        QVERIFY(sharper.on());
        QVERIFY(kept.remove());
    }
    void saysNothingWhenItDoesNotRun()
    {
        // The file says on, but it is not there to ask: that is not the graphics chip's fault.
        QFile file(m_place.filePath(QStringLiteral("kwinrc")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Plugins]\ncrumpet_upscalerEnabled=true\n");
        file.close();
        Sharper sharper;
        QTRY_VERIFY(!sharper.property("did").toString().isEmpty());
        m_bus.unregisterObject(QStringLiteral("/Upscaler"));
        sharper.look();
        QTRY_COMPARE(sharper.property("did").toString(), QString());
        QVERIFY(m_bus.registerObject(QStringLiteral("/Upscaler"), &m_upscaler, QDBusConnection::ExportAllSlots));
        QVERIFY(file.remove());
    }
    void withoutAnAnswerItIsNotOffered()
    {
        Sharper sharper;
        QTRY_VERIFY(sharper.property("able").toBool());
        QSignalSpy failed(&sharper, &Sharper::couldNot);
        QVERIFY(m_bus.unregisterService(QStringLiteral("org.kde.KWin")));
        sharper.look();
        QTRY_VERIFY(!sharper.property("able").toBool());
        sharper.setOn(true);
        QTRY_COMPARE(failed.count(), 1);
        QVERIFY(!sharper.on());
        QVERIFY(m_bus.registerService(QStringLiteral("org.kde.KWin")));
    }
    void seesWhatAnotherProgramChose()
    {
        Sharper sharper;
        QVERIFY(!sharper.on());
        QSignalSpy changed(&sharper, &Sharper::changed);
        QFile file(m_place.filePath(QStringLiteral("kwinrc")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Plugins]\ncrumpet_upscalerEnabled=true\n");
        file.close();
        sharper.look();
        QVERIFY(sharper.on());
        QVERIFY(changed.count() > 0);
    }
};
QTEST_GUILESS_MAIN(SharperTest)
#include "sharper.moc"
