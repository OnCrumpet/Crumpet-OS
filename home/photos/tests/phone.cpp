// Who gets the way to send photos from a phone, and how that app is started. The children's service
// and systemd-run are stand-ins.
#include "../src/phone.h"
#include <QDir>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

class PhoneTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_place;
    QLocalServer m_family;
    const QByteArray grown = R"({"who":"grown"})";
    QByteArray m_says;
    int m_asked = 0;

    QString at(const char *name) const { return m_place.filePath(name); }
    static void write(const QString &path, const QByteArray &text, bool runs = false)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
        if (runs)
            file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    QByteArray started() const
    {
        QFile file(at("started"));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    void systemdRun(int code) { write(at("bin/systemd-run"), "#!/bin/sh\necho \"$@\" >> " + at("started").toUtf8() + "\nexit " + QByteArray::number(code) + "\n", true); }
private Q_SLOTS:
    void initTestCase()
    {
        write(at("data/applications/io.github.oncrumpet.remote.desktop"), "[Desktop Entry]\nName=Phone as remote\n");
        write(at("bin/crumpet-remote"), "#!/bin/sh\n", true);
        qputenv("XDG_DATA_HOME", at("data").toUtf8());
        qputenv("PATH", at("bin").toUtf8()); // Not the real ones, if this computer has them.
        qputenv("CRUMPET_FAMILY_SOCKET", at("family").toUtf8());
        connect(&m_family, &QLocalServer::newConnection, this, [this] {
            auto *line = m_family.nextPendingConnection();
            connect(line, &QLocalSocket::disconnected, line, &QObject::deleteLater);
            connect(line, &QLocalSocket::readyRead, line, [this, line] {
                if (!line->canReadLine())
                    return;
                QCOMPARE(line->readLine(), QByteArray("{\"do\":\"status\"}\n"));
                ++m_asked;
                if (m_says.isEmpty())
                    line->disconnectFromServer();
                else if (m_says != "...")
                    line->write(m_says + '\n');
            });
        });
    }
    void init()
    {
        QFile::remove(at("started"));
        systemdRun(0);
        QVERIFY(m_family.listen(at("family")));
    }
    void cleanup() { m_family.close(); }

    void a_child_does_not_get_it_data()
    {
        QTest::addColumn<QByteArray>("says");
        QTest::newRow("a child") << QByteArray(R"({"who":"c1"})");
        QTest::newRow("nobody said yet who is there") << QByteArray(R"({"who":null})");
    }
    void a_child_does_not_get_it()
    {
        // A grown-up had the TV until now.
        QFETCH(QByteArray, says);
        QWindow window;
        Phone phone;
        m_says = grown;
        phone.look();
        QTRY_COMPARE(phone.app(), QString("Phone as remote"));
        QVERIFY(phone.grown());
        m_says = says;
        phone.look();
        QTRY_COMPARE(phone.app(), QString());
        QVERIFY(!phone.grown());
        m_says = grown;
        phone.look();
        QTRY_COMPARE(phone.app(), QString("Phone as remote"));
        // Pressed before anything told the page.
        m_says = says;
        phone.open(&window);
        QTRY_COMPARE(phone.app(), QString());
        QTest::qWait(1500); // Longer than it waits for KWin.
        QCOMPARE(started(), QByteArray());
    }
    void no_answer_is_no_yes_data()
    {
        QTest::addColumn<QByteArray>("says");
        QTest::newRow("no sense") << QByteArray("grown");
        QTest::newRow("it hangs up") << QByteArray();
        QTest::newRow("it says nothing") << QByteArray("...");
    }
    void no_answer_is_no_yes()
    {
        QFETCH(QByteArray, says);
        QWindow window;
        Phone phone(2000);
        QSignalSpy failed(&phone, &Phone::cannotOpen);
        m_says = grown;
        phone.look();
        QTRY_COMPARE(phone.app(), QString("Phone as remote"));
        m_says = says;
        phone.open(&window);
        QTRY_COMPARE(failed.size(), 1); // It is said,
        QCOMPARE(phone.app(), QString("Phone as remote")); // and can be tried again.
        QTest::qWait(1500); // Longer than it waits for KWin.
        QCOMPARE(started(), QByteArray());
        m_says = grown;
        phone.open(&window);
        QTRY_VERIFY(!started().isEmpty());
    }
    void after_silence_it_asks_again()
    {
        m_says = {};
        m_asked = 0;
        Phone phone(8000, 4000);
        phone.look();
        phone.look();
        phone.look();
        QTRY_COMPARE(m_asked, 3);
        QTRY_COMPARE_WITH_TIMEOUT(m_asked, 4, 30000);
        QTest::qWait(300); // Three times silence is one more question, not three.
        QCOMPARE(m_asked, 4);
        QCOMPARE(phone.app(), QString());
        m_says = grown;
        QTRY_COMPARE_WITH_TIMEOUT(phone.app(), QString("Phone as remote"), 30000);
    }
    void without_the_service_there_are_no_children()
    {
        m_family.close();
        Phone phone;
        phone.look();
        QCOMPARE(phone.app(), QString("Phone as remote"));
    }
    void a_grown_up_opens_it_once()
    {
        m_says = grown;
        QWindow window;
        Phone phone;
        QSignalSpy failed(&phone, &Phone::cannotOpen);
        phone.open(&window);
        phone.open(&window); // Pressed twice.
        QTRY_VERIFY(!started().isEmpty());
        QTest::qWait(300);
        QCOMPARE(started().count("crumpet-remote\n"), 1);
        QVERIFY(started().startsWith("--user "));
        QVERIFY(failed.isEmpty());
        // And again later, once the first press is through.
        QTRY_VERIFY((phone.open(&window), started().count("crumpet-remote\n") > 1));
    }
    void it_says_when_it_did_not_open()
    {
        m_says = grown;
        systemdRun(1);
        QWindow window;
        Phone phone;
        QSignalSpy failed(&phone, &Phone::cannotOpen);
        phone.open(&window);
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(failed.first().first().toString(), QString("Phone as remote"));
    }
    void without_the_app_there_is_nothing_to_open()
    {
        m_says = grown;
        Phone phone;
        phone.look();
        QTRY_COMPARE(phone.app(), QString("Phone as remote"));
        QVERIFY(QFile::rename(at("bin/crumpet-remote"), at("bin/away")));
        phone.look();
        QTRY_COMPARE(phone.app(), QString());
        QVERIFY(QFile::rename(at("bin/away"), at("bin/crumpet-remote")));
    }
};

QTEST_MAIN(PhoneTest)
#include "phone.moc"
