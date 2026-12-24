#include "../src/question.h"
#include <QFile>
#include <QTest>

class QuestionTest : public QObject
{
    Q_OBJECT
    static question::Question change(const QString &escaped)
    {
        return question::of("org.freedesktop.systemd1.manage-units", "Authentication is required", "crumpet-os-change@" + escaped + ".service");
    }
private Q_SLOTS:
    void itSaysWhatIsChanged()
    {
        QCOMPARE(change("add\\x20htop").title, "Add htop to the system?");
        QCOMPARE(change("remove\\x20htop\\x20sl").title, "Take htop, sl off the system?");
        QCOMPARE(change("install\\x20without\\x20gtk\\x2b\\x2b\\x2dold").title, "Update without gtk++-old?");
        QCOMPARE(change("newest").title, "Use newer programs than the tested ones?");
    }
    void otherServicesToo()
    {
        const auto title = [](const char *unit) { return question::of("org.freedesktop.systemd1.manage-units", "What systemd says", unit).title; };
        QCOMPARE(title("crumpet-os-reset.service"), "Erase this device?");
        QCOMPARE(title("crumpet-os-rollback.service"), "Go back to the version before?");
        QCOMPARE(title("crumpet-os-automatic@off.service"), "Turn automatic updates off?");
        QCOMPARE(title("crumpet-os-again@changes.service"), "Try the version with changes again?");
        QCOMPARE(title("something.service"), "What systemd says");
        QCOMPARE(title(""), "What systemd says");
    }
    // What the updater would refuse, or a name made to look like something else.
    void whatCannotBeReadIsNotShown_data()
    {
        QTest::addColumn<QString>("instance");
        for (const char *one : {"", "add", "install", "install\\x20tested\\x20htop", "other\\x20htop", "add\\x20\\x2dSyu", "add\\x20-tmp-evil", "add\\x20Htop",
                                "add\\x20htop\\xe2\\x80\\xae", "add\\x20\\x3cb\\x3ehtop", "add\\x20htop\\x00x", "add\\x20htop\\x25", "add\\x20htop\\x24\\x7bX\\x7d", "add\\x20ht\\x"})
            QTest::newRow(one) << one;
    }
    void whatCannotBeReadIsNotShown()
    {
        QFETCH(QString, instance);
        QCOMPARE(change(instance).title, QString());
    }
    // Or "htop${X}" would be refused here and be htop for the updater.
    void systemdPutsNothingInItsPlace()
    {
        QFile service(SERVICE);
        QVERIFY(service.open(QIODevice::ReadOnly));
        QVERIFY(service.readAll().contains("\nExecStart=:/usr/lib/crumpet-os/updater change %I\n"));
    }
    void aLongListSaysThatThereIsMore()
    {
        QString all;
        for (int i = 0; i < 40; i++)
            all += QString("\\x20package%1").arg(i);
        const auto asked = change("add" + all + "\\x20last");
        QCOMPARE(asked.title, "Add package0, package1, package2, package3, package4 and 36 more to the system?");
        QVERIFY(asked.text.startsWith("package0, package1, package2, package3, package4, package5"));
        QVERIFY(asked.text.endsWith(u'…') && asked.text.size() <= 180);
        QVERIFY(change("add\\x20" + QString(200, 'a')).title.size() < 80);
    }
    // A program may ask for something of its own, with one of our names in its words.
    void onlySystemdSpeaksOfServices()
    {
        QCOMPARE(question::of("org.example.other", "Do it?", "crumpet-os-reset.service").title, "Do it?");
    }
};
QTEST_GUILESS_MAIN(QuestionTest)
#include "question.moc"
