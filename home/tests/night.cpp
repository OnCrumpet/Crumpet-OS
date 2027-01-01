// "Softer loud sounds": what the plugin does to sound, and its switch with a stand-in for systemd.
// Run inside dbus-run-session.
#include "../src/night.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QLibrary>
#include <QSignalSpy>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QtMath>
#include <ladspa.h>
#include <limits>

using namespace Qt::StringLiterals;
using Sound = QList<float>;

/// One unit as systemd lists it: ListUnitsByNames gives a(ssssssouso).
struct Unit { QString name, words, loaded, active, sub, follows; QDBusObjectPath path; uint job = 0; QString kind; QDBusObjectPath jobPath; };
Q_DECLARE_METATYPE(Unit)
QDBusArgument &operator<<(QDBusArgument &to, const Unit &unit)
{
    to.beginStructure();
    to << unit.name << unit.words << unit.loaded << unit.active << unit.sub << unit.follows << unit.path << unit.job << unit.kind << unit.jobPath;
    to.endStructure();
    return to;
}
const QDBusArgument &operator>>(const QDBusArgument &from, Unit &) { return from; }

class Systemd : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.systemd1.Manager")
public:
    QString state = u"inactive"_s;
    bool works = true;
    int asked = 0;
    QStringList did;
public Q_SLOTS:
    QDBusObjectPath StartUnit(const QString &name, const QString &) { did << u"start "_s + name; state = works ? u"active"_s : u"failed"_s; return QDBusObjectPath(u"/job/1"_s); }
    QDBusObjectPath StopUnit(const QString &name, const QString &) { did << u"stop "_s + name; state = u"inactive"_s; return QDBusObjectPath(u"/job/2"_s); }
    QList<Unit> ListUnitsByNames(const QStringList &names) { asked++; return {{names.value(0), u"words"_s, u"loaded"_s, state, u"running"_s, {}, QDBusObjectPath(u"/unit"_s), 0, {}, QDBusObjectPath(u"/"_s)}}; }
};

class NightTest : public QObject
{
    Q_OBJECT
    static constexpr int rate = 48000;
    const LADSPA_Descriptor *m_plugin = nullptr;
    Systemd m_systemd;

    /// What comes out, in the uneven pieces in which a sound server hands it on.
    std::pair<Sound, Sound> through(Sound left, Sound right, int rate = NightTest::rate)
    {
        Sound outLeft(left.size()), outRight(left.size());
        LADSPA_Handle it = m_plugin->instantiate(m_plugin, rate);
        m_plugin->activate(it);
        for (qsizetype at = 0, piece = 1; at < left.size(); at += piece, piece = piece % 1024 * 3 % 1021 + 1) {
            piece = qMin(piece, left.size() - at);
            LADSPA_Data *ports[] = {left.data() + at, right.data() + at, outLeft.data() + at, outRight.data() + at};
            for (int port = 0; port < 4; port++)
                m_plugin->connect_port(it, port, ports[port]);
            m_plugin->run(it, piece);
        }
        m_plugin->cleanup(it);
        return {outLeft, outRight};
    }
    Sound through(const Sound &both, int rate = NightTest::rate) { return through(both, both, rate).first; }
    static Sound tone(double dB, double seconds, double pitch = 700, int rate = NightTest::rate)
    {
        Sound sound;
        for (int i = 0; i < seconds * rate; i++)
            sound << float(std::pow(10, dB / 20) * M_SQRT2 * std::sin(2 * M_PI * pitch * i / rate)); // dB of its average
        return sound;
    }
    static double loud(const Sound &sound, double from, double to, int rate = NightTest::rate)
    {
        double sum = 0;
        for (int i = int(from * rate); i < int(to * rate); i++)
            sum += double(sound[i]) * sound[i];
        return 10 * std::log10(sum / (int(to * rate) - int(from * rate)) + 1e-20);
    }
    static float highest(const Sound &sound)
    {
        float high = 0;
        for (float one : sound)
            high = qMax(high, qAbs(one));
        return high;
    }
    QTemporaryDir m_home;
private Q_SLOTS:
    void initTestCase()
    {
        // A place of its own: other tests that run at the same time have settings too.
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, m_home.path());
        QLibrary library(QStringLiteral(EVENER));
        const auto get = reinterpret_cast<LADSPA_Descriptor_Function>(library.resolve("ladspa_descriptor"));
        QVERIFY2(get, qPrintable(library.errorString()));
        m_plugin = get(0);
        QVERIFY(m_plugin && !get(1));
        // night.conf names these.
        QCOMPARE(QByteArray(m_plugin->Label), "evener");
        QCOMPARE(QByteArray(m_plugin->PortNames[1]), "In right");
        QCOMPARE(QByteArray(m_plugin->PortNames[2]), "Out left");
        qDBusRegisterMetaType<Unit>();
        qDBusRegisterMetaType<QList<Unit>>();
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/org/freedesktop/systemd1"_s, &m_systemd, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(u"org.freedesktop.systemd1"_s));
    }
    void init()
    {
        QSettings(u"crumpet-home"_s, u"settings"_s).clear();
        m_systemd.did.clear();
        m_systemd.works = true;
        m_systemd.asked = 0;
    }

    // Films keep what is said at about -27 dB, and blow things up at -10.
    void wordsStayAndBangsGetSofter()
    {
        const Sound out = through(tone(-30, 2) + tone(-8, 2) + tone(-30, 6));
        const double before = loud(out, 1, 2), bang = loud(out, 2.5, 4), after = loud(out, 9, 10);
        QVERIFY2(qAbs(before + 30) < 1.5, qPrintable(QString::number(before)));
        QVERIFY2(bang < -18 && bang > -24, qPrintable(QString::number(bang)));
        QVERIFY2(qAbs(after - before) < 0.5, qPrintable(QString::number(after)));
    }
    void quietIsNotMadeLouder()
    {
        for (const double dB : {-35.0, -50.0, -70.0})
            for (const double pitch : {60.0, 250.0, 1000.0, 2500.0, 9000.0}) {
                const double out = loud(through(tone(dB, 2, pitch)), 1, 2);
                QVERIFY2(out < dB + 2.1, qPrintable(u"%1 dB, %2 Hz: %3"_s.arg(dB).arg(pitch).arg(out)));
            }
    }
    void lowTonesGetLess() { QVERIFY(loud(through(tone(-40, 2, 50)), 1, 2) < -43); }
    // Out of silence: not even its first moment comes through at full strength.
    void theFirstMomentOfABang()
    {
        const Sound out = through(tone(-80, 1) + tone(-3, 1));
        QVERIFY2(highest(out) <= 0.8901f, qPrintable(QString::number(highest(out))));
        // That it hears a little ahead is what makes this so.
        const float first = highest(out.mid(rate, rate / 100));
        QVERIFY2(first < 0.4f, qPrintable(QString::number(first)));
        QVERIFY2(loud(out, 1.03, 1.06) < -12, qPrintable(QString::number(loud(out, 1.03, 1.06))));
    }
    void neverTooHigh()
    {
        Sound wild;
        quint32 seed = 1;
        for (int i = 0; i < 3 * rate; i++) {
            seed = seed * 1664525 + 1013904223;
            const float noise = float(seed >> 8) / (1 << 23) - 1;
            wild << noise * ((i / 3000) % 4 == 0 ? 1.0f : 0.05f);
        }
        QVERIFY(highest(through(wild)) <= 0.8901f);
    }
    // Too short to count as loud, and still not let through.
    void aClick()
    {
        Sound sound(rate, 0);
        sound[rate / 2] = 1;
        const float high = highest(through(sound));
        QVERIFY2(high <= 0.8901f && high > 0.5f, qPrintable(QString::number(high)));
    }
    void bothSidesTogether()
    {
        const auto [left, right] = through(tone(-8, 2), tone(-30, 2));
        QVERIFY(loud(left, 1, 2) < -18);
        QVERIFY(qAbs(loud(left, 1, 2) - loud(right, 1, 2) - 22) < 0.5);
        const auto [quiet, strong] = through(tone(-30, 2), tone(-8, 2));
        QVERIFY(loud(strong, 1, 2) < -18);
        QVERIFY(qAbs(loud(strong, 1, 2) - loud(quiet, 1, 2) - 22) < 0.5);
    }
    // A broken film can hold anything, and must not silence what comes after it.
    void brokenSamples()
    {
        Sound sound = tone(-30, 3);
        sound[rate / 2] = std::numeric_limits<float>::quiet_NaN();
        sound[rate / 2 + 9] = std::numeric_limits<float>::infinity();
        sound[rate / 2 + 20] = std::numeric_limits<float>::max();
        const Sound out = through(sound);
        for (const float one : out)
            QVERIFY(qIsFinite(one));
        QVERIFY(qAbs(loud(out, 2, 3) + 30) < 1.5);
    }
    void otherRates()
    {
        for (const int rate : {44100, 96000, 192000})
            for (const double pitch : {250.0, 700.0, 2500.0}) {
                const double dB = pitch == 700 ? -8 : -40; // softer, and the tones that are changed
                const double here = loud(through(tone(dB, 2, pitch, rate), rate), 1, 2, rate), usual = loud(through(tone(dB, 2, pitch)), 1, 2);
                QVERIFY2(qAbs(here - usual) < 0.5, qPrintable(u"%1, %2 Hz: %3, %4"_s.arg(rate).arg(pitch).arg(here).arg(usual)));
            }
    }

    void theSwitch()
    {
        {
            Night night(QStringLiteral(EVENER));
            QVERIFY(!night.on());
            // It may still run from before, when this program was ended.
            QTRY_COMPARE(m_systemd.did, QStringList{u"stop crumpet-night-sound.service"_s});
            night.setOn(true);
            QTRY_COMPARE(m_systemd.did.size(), 2);
            QCOMPARE(m_systemd.did.last(), u"start crumpet-night-sound.service"_s);
            QSignalSpy couldNot(&night, &Night::couldNot);
            // It looks whether it runs, a while after it was started.
            QTRY_COMPARE_WITH_TIMEOUT(m_systemd.asked, 1, 20000);
            QTest::qWait(100);
            QCOMPARE(couldNot.count(), 0);
            QVERIFY(night.on());
        }
        Night again(QStringLiteral(EVENER));
        QVERIFY(again.on());
        QTRY_COMPARE(m_systemd.did.size(), 3);
        QCOMPARE(m_systemd.did.last(), u"start crumpet-night-sound.service"_s);
    }
    // The sound server was started anew, and took it along.
    void theSoundComesBack()
    {
        Night night(QStringLiteral(EVENER));
        night.soundIsBack();
        night.setOn(true);
        QTRY_COMPARE(m_systemd.did.size(), 2);
        night.soundIsBack();
        QTRY_COMPARE(m_systemd.did.size(), 3);
        QCOMPARE(m_systemd.did.last(), u"start crumpet-night-sound.service"_s);
    }
    void itDoesNotRun()
    {
        m_systemd.works = false;
        Night night(QStringLiteral(EVENER));
        QSignalSpy couldNot(&night, &Night::couldNot);
        night.setOn(true);
        QTRY_COMPARE_WITH_TIMEOUT(couldNot.count(), 1, 10000);
        QVERIFY(!night.on());
    }
    void withoutThePart()
    {
        Night night(u"/nowhere/evener.so"_s);
        night.setOn(true);
        QVERIFY(!night.on());
        QTest::qWait(50);
        QVERIFY(m_systemd.did.isEmpty());
    }
};
QTEST_GUILESS_MAIN(NightTest)
#include "night.moc"
