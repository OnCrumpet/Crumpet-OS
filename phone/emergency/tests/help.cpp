// What the page makes of emergency-call's words, with a stand-in for it.
#include "help.h"
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class HelpTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_folder;

    /// A program that takes the call until it is told to end, then says `last`. `hang-up` ends with `code`.
    QString program(const QByteArray &last, int code)
    {
        QFile file(m_folder.filePath(u"emergency-call"_s));
        if (!file.open(QFile::WriteOnly | QFile::Truncate))
            return {};
        file.write("#!/bin/sh\ncd " + m_folder.path().toUtf8() + "\ncase $1 in\ncall) rm -f end; echo \"active $2\"; until [ -e end ]; do sleep 0.05; done; printf '" + last
                   + "' ;;\nhang-up) touch end; exit " + QByteArray::number(code) + " ;;\nesac\n");
        file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return file.fileName();
    }

private Q_SLOTS:
    void anEnd_data()
    {
        QTest::addColumn<QByteArray>("last");
        QTest::addColumn<int>("code");
        QTest::addColumn<bool>("unsure");
        QTest::newRow("confirmed") << QByteArray("ended\\n") << 0 << false;
        QTest::newRow("hang-up was refused") << QByteArray("ended\\n") << 1 << true;
        QTest::newRow("call was refused") << QByteArray("unconfirmed\\nended\\n") << 0 << true;
    }
    void anEnd()
    {
        QFETCH(QByteArray, last);
        QFETCH(int, code);
        QFETCH(bool, unsure);
        Help help(program(last, code));
        help.call(u"555012"_s);
        QTRY_COMPARE(help.state(), u"active"_s);
        QVERIFY(!help.unsure());
        help.hangUp();
        QTRY_COMPARE(help.state(), u"ended"_s);
        QTRY_COMPARE(help.findChildren<QProcess *>().size(), 1); // Only the call's own is kept: hang-up was heard.
        QCOMPARE(help.unsure(), unsure);
        // A later hang-up finds no call and ends well. That confirms nothing.
        program(last, 0);
        help.hangUp();
        QTRY_COMPARE(help.findChildren<QProcess *>().size(), 1);
        QCOMPARE(help.unsure(), unsure);
        help.call(u"555012"_s);
        QVERIFY(!help.unsure());
        QTRY_COMPARE(help.state(), u"active"_s);
        help.hangUp();
        QTRY_COMPARE(help.state(), u"ended"_s);
    }
    void noProgram()
    {
        Help help(m_folder.filePath(u"none"_s));
        help.hangUp();
        QTRY_VERIFY(help.unsure());
    }
};

QTEST_GUILESS_MAIN(HelpTest)
#include "help.moc"
