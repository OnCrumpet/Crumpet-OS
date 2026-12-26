// "Put on home screen": a copy that fills the screen and says nothing about where the photo was taken.
#include "../src/homepicture.h"
#include "../../src/behind.h"
#include <QColorSpace>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class HomePictureTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_folder;
    bool put(const QString &path, int turn)
    {
        HomePicture one;
        QSignalSpy done(&one, &HomePicture::done);
        one.use(path, turn);
        return done.wait(20000) && done.first().first().toBool();
    }
private Q_SLOTS:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); QFile::remove(behind::file()); }
    void cleanupTestCase() { QFile::remove(behind::file()); }
    void aCopyWithoutWhatThePhotoSays()
    {
        const QString path = m_folder.filePath("photo #1 %20.png");
        QImage photo(800, 600, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QPainter(&photo).fillRect(0, 300, 800, 300, Qt::blue);
        photo.setText("Comment", "My street 5");
        QVERIFY(photo.save(path));
        QVERIFY(put(path, 0));
        const QImage now(behind::file());
        const QSize screen = QGuiApplication::primaryScreen()->size();
        QVERIFY(now.width() >= qMin(800, screen.width()) && now.width() <= 3840);
        QVERIFY(now.textKeys().isEmpty());
        QVERIFY(qRed(now.pixel(now.width() / 2, 5)) > 200);
        // Turned to the right, what was at the top is on the right.
        QVERIFY(put(path, 1));
        const QImage turned(behind::file());
        QVERIFY(turned.height() > turned.width());
        QVERIFY(qRed(turned.pixel(turned.width() - 5, turned.height() / 2)) > 200 && qBlue(turned.pixel(5, turned.height() / 2)) > 200);
    }
    void whatCannotBeOpenedLeavesTheOldOne()
    {
        const QString path = m_folder.filePath("broken.jpg");
        QFile broken(path);
        QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("\xff\xd8\xff not a photo") > 0);
        broken.close();
        const QByteArray before = [] { QFile file(behind::file()); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray(); }();
        QVERIFY(!before.isEmpty());
        QVERIFY(!put(path, 0));
        QFile after(behind::file());
        QVERIFY(after.open(QIODevice::ReadOnly));
        QCOMPARE(after.readAll(), before);
    }
};
QTEST_MAIN(HomePictureTest)
#include "homepicture.moc"
