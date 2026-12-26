// Whether phones always find this TV: what is written down, and that both programs that change it agree.
#include "../src/casting.h"
#include <QDir>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class CastingTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_folder;
    QString at(const QString &name) const { return m_folder.filePath(name); }
    QStringList kept() const { return QDir(at(u"config/crumpet-cast"_s)).entryList(QDir::Files); }
    /// What was started, by the stand-in for systemctl.
    QByteArray started() const
    {
        QFile file(at(u"started"_s));
        return file.open(QFile::ReadOnly) ? file.readAll() : QByteArray();
    }
    void program(const QString &name, const QByteArray &does)
    {
        QFile file(at(u"bin/"_s + name));
        QVERIFY(file.open(QFile::WriteOnly));
        file.write("#!/bin/sh\n" + does + '\n');
        file.close();
        QVERIFY(file.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    }
    /// One that must start shows that nothing came before it.
    void nothingStarted()
    {
        QDir(at(u"config"_s)).removeRecursively();
        QFile::remove(at(u"config/crumpet-cast"_s));
        QVERIFY(QProcess::startDetached(u"systemctl"_s, {u"last"_s}));
        QTRY_VERIFY(started().contains("last\n"));
        QCOMPARE(started(), QByteArray("last\n"));
    }
private Q_SLOTS:
    void init()
    {
        QDir(m_folder.path()).removeRecursively();
        QVERIFY(QDir().mkpath(at(u"bin"_s)));
        qputenv("PATH", at(u"bin"_s).toUtf8());
        qputenv("XDG_CONFIG_HOME", at(u"config"_s).toUtf8());
        program(u"crumpet-cast"_s, "");
        program(u"systemctl"_s, "echo \"$@\" >> " + at(u"started"_s).toUtf8());
    }
    void withoutTheAppNothingIsAsked()
    {
        QVERIFY(QFile::remove(at(u"bin/crumpet-cast"_s)));
        QVERIFY(!Casting(Casting::AtOnce).property("able").toBool());
        QVERIFY(!QDir(at(u"config"_s)).exists());
    }
    /// In the first setup, where the app must not start yet.
    void yesAndNo()
    {
        Casting casting(Casting::WithTheSession);
        QVERIFY(casting.property("able").toBool() && !casting.on());
        QVERIFY(casting.choose(false));
        // The app still asks once.
        QCOMPARE(kept(), QStringList());
        QVERIFY(casting.choose(true) && casting.on());
        QCOMPARE(kept(), (QStringList{u"always"_s, u"chosen"_s}));
        QVERIFY(casting.choose(false) && !casting.on());
        QCOMPARE(kept(), QStringList{u"chosen"_s});
        nothingStarted();
    }
    void yesStartsTheApp()
    {
        Casting casting(Casting::AtOnce);
        QVERIFY(casting.choose(false));
        QVERIFY(casting.choose(true));
        QTRY_COMPARE(started(), QByteArray("--user --no-block start crumpet-cast.service\n"));
        // Its own condition reads this file.
        QFile unit(QStringLiteral(CAST_DIR "/session/crumpet-cast.service"));
        QVERIFY(unit.open(QFile::ReadOnly));
        QVERIFY(unit.readAll().contains("\nConditionPathExists=%E/crumpet-cast/always\n"));
    }
    /// The app has the same switch.
    void aChangeFromOutsideShows()
    {
        Casting casting(Casting::AtOnce), app(Casting::WithTheSession);
        QSignalSpy changed(&casting, &Casting::changed);
        QVERIFY(app.choose(true));
        QTRY_VERIFY(!changed.isEmpty());
        QVERIFY(casting.on());
    }
    /// Or the app would never ask somebody whose yes was lost and who said no then.
    void aYesThatWasNotKeptLeavesNothing()
    {
        Casting casting(Casting::AtOnce);
        QVERIFY(QDir().mkpath(at(u"config/crumpet-cast/always/in the way"_s)));
        QFile::remove(at(u"started"_s));
        casting.choose(true);
        QCOMPARE(kept(), QStringList());
        nothingStarted();
    }
    void whatCannotBeKeptIsSaid()
    {
        QVERIFY(QDir().mkpath(at(u"config"_s)));
        QFile file(at(u"config/crumpet-cast"_s)); // where the folder should be
        QVERIFY(file.open(QFile::WriteOnly));
        Casting casting(Casting::AtOnce);
        QVERIFY(!casting.choose(true));
        QVERIFY(casting.choose(false));
        // Once there is room again, this follows the app as if there had been from the start.
        QVERIFY(file.remove());
        QVERIFY(casting.choose(false));
        QSignalSpy changed(&casting, &Casting::changed);
        QVERIFY(Casting(Casting::WithTheSession).choose(true));
        QTRY_VERIFY(!changed.isEmpty());
        nothingStarted();
    }
};

QTEST_GUILESS_MAIN(CastingTest)
#include "casting.moc"
