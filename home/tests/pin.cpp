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
case $* in
status) printf '{"mode": "%s"}' "$(cat mode)"; exit ;;
"lock-screen status") printf '{"mode": "%s"}' "$(cat lock-mode)"; exit ;;
esac
echo "$*" > asked; cat > typed
if [ -s trouble ]; then cat trouble >&2; exit 1; fi
cat after > mode; cat after > lock-mode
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
        // The other one is always the other way round.
        const QString other = mode == "ask" ? u"open"_s : u"ask"_s;
        write("mode", of == Pin::System ? mode : other);
        write("lock-mode", of == Pin::LockScreen ? mode : other);
        write("trouble", {});
        write("after", pin.isEmpty() ? u"open"_s : u"ask"_s);
        Pin one{Pin::Of(of)};
        QSignalSpy known(&one, &Pin::changed), chosen(&one, &Pin::chosen);
        QVERIFY(known.wait());
        QCOMPARE(one.property("on").toBool(), mode == "ask");
        one.choose(pin, old);
        QVERIFY(chosen.wait());
        QCOMPARE(chosen[0][0].toString(), QString());
        QTEST(read(m_place.filePath("asked")), "asked");
        QTEST(read(m_place.filePath("typed")), "typed");
        QTRY_COMPARE(one.property("on").toBool(), !pin.isEmpty());
    }
    void changedElsewhere_data()
    {
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("now");
        QTest::addColumn<QString>("old");
        QTest::newRow("switched off") << "ask" << "open" << "1111";
        QTest::newRow("chosen") << "open" << "ask" << "";
    }
    void changedElsewhere()
    {
        QFETCH(QString, before);
        QFETCH(QString, now);
        QFETCH(QString, old);
        write("mode", before);
        write("trouble", {});
        QFile::remove(m_place.filePath("typed"));
        Pin one(Pin::System);
        QSignalSpy known(&one, &Pin::changed), chosen(&one, &Pin::chosen);
        QVERIFY(known.wait());
        write("mode", now);
        one.choose(u"2580"_s, old);
        QVERIFY(chosen.wait());
        QVERIFY(!chosen[0][0].toString().isEmpty());
        QVERIFY(!QFile::exists(m_place.filePath("typed")));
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
    void withoutTheProgram()
    {
        Pin one(Pin::System);
        QSignalSpy known(&one, &Pin::changed), chosen(&one, &Pin::chosen);
        QVERIFY(known.wait());
        const QString program = m_place.filePath("crumpet-os-protect");
        QVERIFY(QFile::rename(program, program + ".away"));
        one.choose(u"2580"_s, one.property("on").toBool() ? u"1111"_s : QString());
        const bool answered = chosen.count() || chosen.wait();
        QVERIFY(QFile::rename(program + ".away", program));
        QVERIFY(answered);
        QVERIFY(!chosen[0][0].toString().isEmpty());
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
