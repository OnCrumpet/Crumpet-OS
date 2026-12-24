// What Photos asks udisks for. Started with "udisks", this program is a stand-in for it, with one stick.
#include "../src/drives.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusVirtualObject>
#include <QElapsedTimer>
#include <QProcess>
#include <QTest>
#include <memory>

using namespace Qt::StringLiterals;
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
using Paths = QList<QByteArray>;
Q_DECLARE_METATYPE(Interfaces)
Q_DECLARE_METATYPE(Objects)
Q_DECLARE_METATYPE(Paths)

static const QString service = u"org.freedesktop.UDisks2"_s, top = u"/org/freedesktop/UDisks2"_s;

class Udisks : public QDBusVirtualObject
{
public:
    int answersAfter = 0;
    bool refuses = false, mounted = false, asked = false;
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &call, const QDBusConnection &bus) override
    {
        const QString its = top + u"/drives/stick"_s;
        if (call.member() == "GetManagedObjects"_L1) {
            Objects objects;
            objects[QDBusObjectPath(its)][service + u".Drive"_s] = {{u"Removable"_s, true}, {u"ConnectionBus"_s, u"usb"_s}};
            Interfaces &stick = objects[QDBusObjectPath(top + u"/block_devices/sda"_s)];
            stick[service + u".Block"_s] = {{u"Drive"_s, QVariant::fromValue(QDBusObjectPath(its))}, {u"Size"_s, qulonglong(1000000)}, {u"IdLabel"_s, u"HOLIDAYS"_s}};
            stick[service + u".Filesystem"_s] = {{u"MountPoints"_s, QVariant::fromValue(mounted ? Paths{"/run/media/HOLIDAYS"} : Paths{})}};
            return bus.send(call.createReply(QVariant::fromValue(objects)));
        }
        if (call.member() == "Mount"_L1) {
            if (asked) // It is mounted, or about to be.
                return bus.send(call.createErrorReply(service + u".Error.AlreadyMounted"_s, u"already"_s));
            asked = true;
            QTimer::singleShot(answersAfter, this, [this, call, bus] {
                mounted = !refuses;
                bus.send(refuses ? call.createErrorReply(service + u".Error.Failed"_s, u"broken"_s) : call.createReply(u"/run/media/HOLIDAYS"_s));
            });
            return true;
        }
        if (call.member() == "Unmount"_L1) {
            mounted = asked = false;
            bus.send(call.createReply());
            // As udisks does, so that whoever looked a moment before knows.
            auto gone = QDBusMessage::createSignal(call.path(), u"org.freedesktop.DBus.Properties"_s, u"PropertiesChanged"_s);
            gone << service + u".Filesystem"_s << QVariantMap{{u"MountPoints"_s, QVariant::fromValue(Paths{})}} << QStringList();
            return bus.send(gone);
        }
        // What only the test asks.
        if (call.member() == "Asked"_L1 || call.member() == "Mounted"_L1)
            return bus.send(call.createReply(call.member() == "Asked"_L1 ? asked : mounted));
        return false;
    }
};

class DrivesTest : public QObject
{
    Q_OBJECT
    std::unique_ptr<QProcess> m_udisks;
    void plugIn(const QStringList &how = {})
    {
        m_udisks = std::make_unique<QProcess>();
        m_udisks->setProcessChannelMode(QProcess::ForwardedChannels);
        m_udisks->start(QCoreApplication::applicationFilePath(), QStringList{u"udisks"_s} + how);
        QTRY_VERIFY(QDBusConnection::systemBus().interface()->isServiceRegistered(service));
    }
    /// -1 if it does not answer, which is neither yes nor no.
    static int says(const QString &what)
    {
        const QDBusReply<bool> reply = QDBusConnection::systemBus().call(QDBusMessage::createMethodCall(service, top, service, what));
        return reply.isValid() ? reply.value() : -1;
    }
private Q_SLOTS:
    void cleanup()
    {
        m_udisks->kill();
        QVERIFY(m_udisks->waitForFinished());
        QTRY_VERIFY(!QDBusConnection::systemBus().interface()->isServiceRegistered(service));
    }
    void a_stick_is_let_go_of()
    {
        plugIn();
        auto drives = std::make_unique<Drives>();
        QTRY_COMPARE(drives->list().size(), 1);
        QCOMPARE(says(u"Mounted"_s), 1);
        drives.reset();
        QCOMPARE(says(u"Mounted"_s), 0);
    }
    void also_when_it_is_still_being_opened()
    {
        plugIn({u"after=500"_s});
        auto drives = std::make_unique<Drives>();
        QTRY_COMPARE(says(u"Asked"_s), 1);
        QCOMPARE(says(u"Mounted"_s), 0);
        drives.reset();
        // Nothing opens it after the end either.
        QTest::qWait(1000);
        QCOMPARE(says(u"Mounted"_s), 0);
    }
    void one_that_was_just_closed_takes_no_stick_away()
    {
        plugIn({u"after=500"_s});
        auto closing = std::make_unique<Drives>();
        QTRY_COMPARE(says(u"Asked"_s), 1);
        auto drives = std::make_unique<Drives>();
        closing.reset();
        QTRY_COMPARE(says(u"Mounted"_s), 1);
        QTRY_COMPARE(drives->list().size(), 1);
        drives.reset();
        QCOMPARE(says(u"Mounted"_s), 0);
    }
    void one_that_cannot_be_opened_holds_nothing_up()
    {
        plugIn({u"after=200"_s, u"refuses"_s});
        auto drives = std::make_unique<Drives>();
        QTRY_COMPARE(says(u"Asked"_s), 1);
        QElapsedTimer took;
        took.start();
        drives.reset();
        QVERIFY(took.elapsed() < 9000); // Otherwise it waited in vain.
    }
    void what_somebody_else_opened_stays()
    {
        plugIn({u"mounted"_s});
        auto drives = std::make_unique<Drives>();
        QTRY_COMPARE(drives->list().size(), 1);
        drives.reset();
        QCOMPARE(says(u"Mounted"_s), 1);
    }
};

int main(int count, char **words)
{
    QCoreApplication app(count, words);
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    qDBusRegisterMetaType<Paths>();
    const QStringList how = app.arguments();
    if (how.value(1) != "udisks"_L1) {
        DrivesTest test;
        return QTest::qExec(&test, count, words);
    }
    Udisks udisks;
    udisks.refuses = how.contains("refuses"_L1);
    udisks.mounted = how.contains("mounted"_L1);
    for (const QString &word : how)
        if (word.startsWith("after="_L1))
            udisks.answersAfter = word.mid(6).toInt();
    auto bus = QDBusConnection::systemBus();
    if (!bus.registerVirtualObject(top, &udisks, QDBusConnection::SubPath) || !bus.registerService(service))
        return 1;
    return app.exec();
}

#include "drives.moc"
