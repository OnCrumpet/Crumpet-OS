// The magnifier's steps, with a stand-in for KWin. Run inside dbus-run-session.
#include "../src/magnifier.h"
#include <KConfig>
#include <KConfigGroup>
#include <QDBusConnection>
#include <QSignalSpy>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class Kwin : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kwin.Effects")
public:
    double zoom = 1;
    bool has = true;
public Q_SLOTS:
    // As KWin 6.8.4 says it.
    QString supportInformation(const QString &name) { return has && name == "zoom"_L1 ? u"zoom:\nzoomFactor: 1.41421\nmouseTracking: 1\nfocusDelay: 350\nmoveFactor: 20\ntargetZoom: %1\n"_s.arg(zoom) : QString(); }
};
class Keys : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kglobalaccel.Component")
public:
    explicit Keys(Kwin *kwin) : m_kwin(kwin) {}
public Q_SLOTS:
    void invokeShortcut(const QString &name)
    {
        if (name == "view_zoom_in"_L1)
            m_kwin->zoom *= Magnifier::step;
        else if (name == "view_zoom_out"_L1)
            m_kwin->zoom /= Magnifier::step;
        else if (name == "view_actual_size"_L1)
            m_kwin->zoom = 1;
    }
private:
    Kwin *m_kwin;
};

class MagnifierTest : public QObject
{
    Q_OBJECT
    Kwin m_kwin;
    Keys m_keys{&m_kwin};
    bool near(double zoom) const { return qAbs(m_kwin.zoom - zoom) < 0.001; }
    QTemporaryDir m_home;
private Q_SLOTS:
    void initTestCase()
    {
        // A place of its own: other tests that run at the same time have settings too.
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_home.path());
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/Effects"_s, &m_kwin, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerObject(u"/component/kwin"_s, &m_keys, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(u"org.kde.KWin"_s));
        QVERIFY(bus.registerService(u"org.kde.kglobalaccel"_s));
    }
    void init()
    {
        m_kwin.zoom = 1;
        m_kwin.has = true;
        QSettings(u"crumpet-home"_s, u"settings"_s).clear();
    }
    void goesUpAndDown()
    {
        Magnifier glass;
        QTRY_VERIFY(glass.property("able").toBool());
        QVERIFY(!glass.offered());
        glass.setLevel(2);
        QTRY_VERIFY(near(2.0));
        QCOMPARE(glass.zoom(), 2.0);
        glass.setLevel(9);
        QCOMPARE(glass.level(), 4);
        QTRY_VERIFY(near(4.0));
        glass.setLevel(1);
        QTRY_VERIFY(near(1.41421));
        glass.setLevel(-3);
        QTRY_VERIFY(near(1.0));
        QCOMPARE(glass.level(), 0);
    }
    // KWin keeps it over a restart, and a keyboard changes it too. The quick menu then has to have the way back.
    void followsKwin()
    {
        m_kwin.zoom = 2.82843;
        Magnifier glass;
        QTRY_COMPARE(glass.level(), 3);
        QVERIFY(glass.offered());
        m_kwin.zoom = 1;
        glass.look();
        QTRY_COMPARE(glass.level(), 0);
    }
    void withoutTheEffect()
    {
        m_kwin.has = false;
        Magnifier glass;
        QTest::qWait(100);
        QVERIFY(!glass.property("able").toBool());
        glass.setLevel(2);
        QCOMPARE(glass.level(), 0);
    }
    void answers()
    {
        QCOMPARE(Magnifier::levelIn(u"zoom:\ntargetZoom: 1\n"_s), 0);
        QCOMPARE(Magnifier::levelIn(u"zoom:\ntargetZoom: 4\n"_s), 4);
        QCOMPARE(Magnifier::levelIn(u"zoom:\ntargetZoom: much\n"_s), -1);
        QCOMPARE(Magnifier::levelIn(u"zoom:\nzoomFactor: 2\n"_s), -1);
        QCOMPARE(Magnifier::levelIn({}), -1);
    }
    /// What the session tells KWin has to be what is counted with here.
    void theSessionsSettings()
    {
        const KConfig file(QStringLiteral(KWINRC), KConfig::SimpleConfig);
        const auto zoom = file.group(u"Effect-zoom"_s);
        QCOMPARE(zoom.readEntry("ZoomFactor", 0.0), Magnifier::step);
        QCOMPARE(zoom.readEntry("MouseTracking", 0), 1);
    }
};
QTEST_GUILESS_MAIN(MagnifierTest)
#include "magnifier.moc"
