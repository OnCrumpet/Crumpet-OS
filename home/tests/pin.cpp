// What is given to crumpet-os-protect, and what is made of its answers.
#include "../src/pin.h"
#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class PinTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_place;
    QString read(const QString &path)
    {
        QFile file(path);
        return file.open(QFile::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }
    void write(const QString &name, const QString &text)
    {
        QFile file(m_place.filePath(name));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text.toUtf8());
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
private Q_SLOTS:
    void initTestCase()
    {
        write("crumpet-os-protect", R"sh(#!/bin/bash
cd "$(dirname "$0")"
case $* in *status) printf '{"mode": "%s"}' "$(cat mode)"; exit ;; esac
echo "$*" > asked; cat > typed
if [ -s trouble ]; then cat trouble >&2; exit 1; fi
)sh");
        qputenv("PATH", m_place.path().toUtf8() + ':' + qgetenv("PATH"));
    }
    void whatIsGiven_data()
    {
        QTest::addColumn<int>("of");
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("pin");
        QTest::addColumn<QString>("old");
        QTest::addColumn<QString>("asked");
        QTest::addColumn<QString>("typed");
        // The two must never be taken for each other.
        QTest::newRow("the first of the system") << int(Pin::System) << "open" << "2580" << "" << "choose ask\n" << "2580\n";
        QTest::newRow("another") << int(Pin::System) << "ask" << "2580" << "1111" << "choose ask\n" << "1111\n2580\n";
        QTest::newRow("none") << int(Pin::System) << "ask" << "" << "1111" << "choose open\n" << "1111\n";
        QTest::newRow("the first of the lock screen") << int(Pin::LockScreen) << "" << "2580" << "" << "lock-screen choose ask\n" << "2580\n";
        QTest::newRow("no other for the lock screen") << int(Pin::LockScreen) << "ask" << "" << "1111" << "lock-screen choose open\n" << "1111\n";
    }
    void whatIsGiven()
    {
        QFETCH(int, of);
        QFETCH(QString, mode);
        QFETCH(QString, pin);
        QFETCH(QString, old);
        write("mode", mode);
        write("trouble", {});
        Pin one{Pin::Of(of)};
        QSignalSpy known(&one, &Pin::changed), chosen(&one, &Pin::chosen);
        QVERIFY(known.wait());
        QCOMPARE(one.property("on").toBool(), mode == "ask");
        one.choose(pin, old);
        QVERIFY(chosen.wait());
        QCOMPARE(chosen[0][0].toString(), QString());
        QTEST(read(m_place.filePath("asked")), "asked");
        QTEST(read(m_place.filePath("typed")), "typed");
    }
    void onlyAWrongPinIsAskedForAgain_data()
    {
        QTest::addColumn<QString>("trouble");
        QTest::addColumn<bool>("wrong");
        QTest::newRow("wrong") << "That is not the PIN.\n" << true;
        QTest::newRow("still needed") << "Remove the children's profiles first.\n" << false;
        QTest::newRow("too often") << "Too many wrong PINs. Try again in 2 minutes.\n" << false;
    }
    void onlyAWrongPinIsAskedForAgain()
    {
        QFETCH(QString, trouble);
        write("mode", u"ask"_s);
        write("trouble", trouble);
        Pin one(Pin::System);
        QSignalSpy known(&one, &Pin::changed), chosen(&one, &Pin::chosen);
        QVERIFY(known.wait());
        one.choose({}, u"1111"_s);
        QVERIFY(chosen.wait());
        QCOMPARE(chosen[0][0].toString(), trouble.trimmed());
        QTEST(chosen[0][1].toBool(), "wrong");
    }
    // They are only translated as long as the system says them like this.
    void theSystemSaysTheseSentences()
    {
        const QString root = QStringLiteral(ROOT_DIR), protect = read(root + "/mkosi.extra/usr/lib/crumpet-os/protect");
        QVERIFY(protect.contains("No(\"That is not the PIN.\")"));
        QVERIFY(protect.contains("No(f\"Too many wrong PINs. Try again in {minutes} minute{'s' * (minutes > 1)}.\")"));
        QVERIFY(protect.contains("\"This could not be kept. The disk may be full.\""));
        QVERIFY(read(root + "/mkosi.extra/usr/bin/crumpet-os-protect").contains("\"This can only be done by someone at the device.\""));
        QVERIFY(read(root + "/home/family/family").contains("\"Remove the children's profiles first.\\n\""));
        QCOMPARE(Pin::inWords(u"Too many wrong PINs. Try again in 1 minute."_s), u"Too many wrong PINs. Try again in 1 minute."_s);
        QCOMPARE(Pin::inWords(u"Too many wrong PINs. Try again in 60 minutes."_s), u"Too many wrong PINs. Try again in 60 minutes."_s);
        QCOMPARE(Pin::inWords(u"Something else."_s), u"Something else."_s);
    }
};
QTEST_GUILESS_MAIN(PinTest)
#include "pin.moc"
