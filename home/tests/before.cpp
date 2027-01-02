// What is given to crumpet-os-old-system, and what is made of its answers.
#include "../src/before.h"
#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class BeforeTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_place;
    QByteArray read(const QString &name)
    {
        QFile file(m_place.filePath(name));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    void write(const QString &name, const QByteArray &text)
    {
        QFile file(m_place.filePath(name));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write(text);
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
private Q_SLOTS:
    void initTestCase()
    {
        write(u"crumpet-os-old-system"_s, R"sh(#!/bin/bash
cd "$(dirname "$0")"
echo "$*" >> asked
[ "$1" != copy ] || cat > typed
cat "says-$1"
)sh");
        write(u"says-look"_s, R"({"state": "", "name": "Fedora", "gets": 97000000000, "encrypted": true, "readable": true, "copied": false, "why": ""})");
        qputenv("PATH", m_place.path().toUtf8() + ':' + qgetenv("PATH"));
    }
    void itsFilesComeOver()
    {
        Before before;
        QSignalSpy came(&before, &Before::came), changed(&before, &Before::changed);
        before.look();
        QVERIFY(changed.wait());
        QCOMPARE(before.name(), u"Fedora"_s);
        QVERIFY(before.encrypted() && before.readable() && !before.copied());
        QCOMPARE(before.gets(), 97e9);
        write(u"says-copy"_s, "{\"percent\": 50}\n{\"done\": true, \"folder\": \"From Fedora\"}\n");
        before.copy(u"old wörds"_s);
        QCOMPARE(before.property("busy").toString(), u"copy"_s);
        before.remove(); // Not both at once.
        QVERIFY(came.wait());
        QCOMPARE(came[0][0].toString(), u"From Fedora"_s);
        QCOMPARE(read(u"typed"_s), "old wörds\n"_ba);
        QCOMPARE(before.property("percent").toInt(), 50);
        QVERIFY(!read(u"asked"_s).contains("remove"));
        QVERIFY(!read(u"asked"_s).contains("old w"));
    }
    void whatDidNotWorkIsSaid_data()
    {
        QTest::addColumn<QByteArray>("says");
        QTest::addColumn<QString>("why");
        QTest::newRow("a reason") << R"({"failed": "used"})"_ba << u"used"_s;
        QTest::newRow("it ended without a word") << QByteArray() << u"other"_s;
        QTest::newRow("it was cut off") << "{\"percent\": 50}\n"_ba << u"other"_s;
    }
    void whatDidNotWorkIsSaid()
    {
        QFETCH(QByteArray, says);
        QFETCH(QString, why);
        write(u"says-remove"_s, says.isEmpty() || says.endsWith('\n') ? says : says + '\n');
        Before before;
        QSignalSpy removed(&before, &Before::removed), couldNot(&before, &Before::couldNot);
        before.remove();
        QVERIFY(couldNot.wait());
        QCOMPARE(couldNot[0][1].toString(), why);
        QCOMPARE(removed.count(), 0);
        QVERIFY(before.property("busy").toString().isEmpty());
    }
};

QTEST_GUILESS_MAIN(BeforeTest)
#include "before.moc"
