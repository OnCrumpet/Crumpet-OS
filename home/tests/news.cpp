// The home screens repeat what the updater says, to translate it. Here both have to say the same.
#include "../src/news.h"
#include <QProcess>
#include <QTest>

class NewsTest : public QObject
{
    Q_OBJECT
    // The updater's own function, with what it looks at. jq only packs and unpacks.
    static QStringList says(const QString &held, const QString &failed, const QString &left, const QString &running, const QString &base, const QStringList &packages)
    {
        QProcess bash;
        bash.start("bash", QStringList{"-uc", R"(
            jq() { case $* in *packages*) [ "$held" = unknown ] || printf %s "$held" ;; *.version*) echo 2 ;; *) printf '%s\n' "$kind" "$version" "$title" "$text" ;; esac; }
            source <(sed -n '/^news() {/,/^}/p' "$1")
            held=$2 failed=$3 went_back_from=$4 running=$5 base=$6 packages=("${@:7}")
            news)", "test", UPDATER, held, failed, left, running, base} + packages);
        bash.waitForFinished();
        return QString::fromUtf8(bash.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
    }
private Q_SLOTS:
    void bothSayTheSame_data()
    {
        QTest::addColumn<QString>("held");
        QTest::addColumn<QString>("failed");
        QTest::addColumn<QString>("left");
        QTest::addColumn<QString>("running");
        QTest::addColumn<QString>("base");
        QTest::addColumn<QStringList>("packages");
        QTest::addColumn<QStringList>("added"); // What Device takes from the status.
        const QStringList none, two{"htop", "sl"};
        QTest::newRow("held back, by these") << "htop, sl" << "" << "" << "1.1" << "1" << QStringList{"htop", "sl", "vim"} << two;
        QTest::newRow("held back, by any of them") << "unknown" << "" << "" << "1.1" << "1" << two << two;
        QTest::newRow("held back, by nobody knows what") << "unknown" << "" << "" << "1.1" << "1" << none << none;
        QTest::newRow("a version failed") << "null" << "2" << "" << "1" << "1" << none << none;
        QTest::newRow("a change failed") << "null" << "1.1" << "" << "1" << "1" << none << none;
        QTest::newRow("a higher number is no change") << "null" << "11" << "" << "1" << "1" << none << none;
        QTest::newRow("went back") << "null" << "" << "2" << "1" << "1" << none << none;
        QTest::newRow("went back to the tested one") << "null" << "" << "1.1" << "1" << "1" << none << none;
        QTest::newRow("went back a change") << "null" << "" << "1.2" << "1.1" << "1" << two << none;
    }
    void bothSayTheSame()
    {
        QFETCH(QString, held);
        QFETCH(QString, failed);
        QFETCH(QString, left);
        QFETCH(QString, running);
        QFETCH(QString, base);
        QFETCH(QStringList, packages);
        QFETCH(QStringList, added);
        const QStringList system = says(held, failed, left, running, base, packages);
        QCOMPARE(system.size(), 4);
        const auto ours = news::inWords({{"kind", system[0]}, {"version", system[1]}}, running, base, added);
        QCOMPARE(ours["title"].toString(), system[2]);
        QCOMPARE(ours["text"].toString(), system[3]);
    }
    void whatIsNewStaysAsItIs()
    {
        const QVariantMap later{{"kind", "something"}, {"version", "2"}, {"title", "One"}, {"text", "Two"}};
        QCOMPARE(news::inWords(later, "1", "1", {}), later);
    }
};
QTEST_GUILESS_MAIN(NewsTest)
#include "news.moc"
