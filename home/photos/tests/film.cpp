#include "../src/film.h"
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class FilmTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void whereItGotToIsNoEnd()
    {
        QTemporaryDir folder;
        const QString path = folder.filePath("film");
        Film film;
        QStringList heard;
        connect(&film, &Film::reached, this, [&](qint64 place, qint64 duration) { heard << QStringLiteral("%1 of %2").arg(place).arg(duration); });
        connect(&film, &Film::ended, this, [&](const QString &how) { heard << how; });
        film.play(path, "A title", 1, 5000, "org.example.films", "previous");
        QVERIFY(film.playing());
        QTRY_VERIFY(!film.playing());
        QCOMPARE(heard, QStringList({"0 of 90000", "10000 of 90000", "12345 of 90000", "next"}));
        QFile asked(path);
        QVERIFY(asked.open(QIODevice::ReadOnly));
        QCOMPARE(asked.readAll(), "video\n" + path.toUtf8() + "\nA title\n1\n5000\norg.example.films\nprevious\n");
    }
};
QTEST_MAIN(FilmTest)
#include "film.moc"
