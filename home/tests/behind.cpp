// A picture of one's own behind the home screen: words on it can always be read.
#include "../src/behind.h"
#include <QRandomGenerator>
#include <QTest>
#include <cmath>

class BehindTest : public QObject
{
    Q_OBJECT
    static double light(QRgb c)
    {
        const auto part = [](int v) { const double s = v / 255.0; return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); };
        return 0.2126 * part(qRed(c)) + 0.7152 * part(qGreen(c)) + 0.0722 * part(qBlue(c));
    }
private Q_SLOTS:
    void wordsCanBeReadOnAnyPicture()
    {
        QImage white(400, 300, QImage::Format_RGB32), night(400, 300, QImage::Format_RGB32), noise(400, 300, QImage::Format_RGB32), clear(400, 300, QImage::Format_ARGB32);
        white.fill(Qt::white);
        clear.fill(Qt::transparent);
        night.fill(QColor(8, 8, 20));
        QPainter(&night).fillRect(100, 100, 30, 30, Qt::white); // a lamp in the dark
        QRandomGenerator chance(3);
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 400; ++x)
                noise.setPixel(x, y, chance.generate() | 0xff000000);
        QList<QImage> all{white, night, noise, clear};
        for (const auto colour : {Qt::red, Qt::green, Qt::blue, Qt::yellow, Qt::cyan, Qt::magenta}) {
            // Strong ones as a small spot too, which most of the picture does not make darker.
            for (QImage one : {white, night}) {
                QPainter(&one).fillRect(0, 0, 400, one.pixel(0, 0) == white.pixel(0, 0) ? 300 : 40, colour);
                all << one;
            }
        }
        for (const QImage &one : std::as_const(all)) {
            const QImage now = behind::readable(one, {192, 108});
            QCOMPARE(now.size(), QSize(192, 108));
            double most = 0;
            for (int y = 0; y < now.height(); ++y)
                for (int x = 0; x < now.width(); ++x)
                    most = std::max(most, light(now.pixel(x, y)));
            // Look.text and Look.dim, with what WCAG asks for small words: 4.5 to 1, or 7 to 1 to be good.
            QVERIFY2((light(qRgb(0xf3, 0xf4, 0xf8)) + 0.05) / (most + 0.05) >= 7, qPrintable(QString::number(most)));
            QVERIFY2((light(qRgb(0xaa, 0xb2, 0xc3)) + 0.05) / (most + 0.05) >= 4.5, qPrintable(QString::number(most)));
        }
    }
    void thePictureIsStillSeen()
    {
        // Half dark, half bright, and higher than the screen: the middle of it is shown.
        QImage tall(100, 300, QImage::Format_RGB32);
        tall.fill(Qt::red);
        QPainter painter(&tall);
        painter.fillRect(0, 100, 50, 100, QColor(40, 40, 40));
        painter.fillRect(50, 100, 50, 100, QColor(200, 200, 200));
        painter.end();
        const QImage now = behind::readable(tall, {160, 90});
        QCOMPARE(qRed(now.pixel(20, 45)), qBlue(now.pixel(20, 45)));
        QVERIFY(qGray(now.pixel(140, 45)) - qGray(now.pixel(20, 45)) > 30);
        // A blue sky stays blue.
        QImage sky(160, 90, QImage::Format_RGB32);
        sky.fill(QColor(120, 180, 245));
        const QColor blue = behind::readable(sky, sky.size()).pixelColor(5, 5);
        QVERIFY(std::abs(blue.hsvHueF() - QColor(120, 180, 245).hsvHueF()) < 0.02 && std::abs(blue.hsvSaturationF() - QColor(120, 180, 245).hsvSaturationF()) < 0.05);
        QVERIFY(behind::readable({}, {160, 90}).isNull());
        QVERIFY(behind::readable(tall, {}).isNull());
    }
};
QTEST_GUILESS_MAIN(BehindTest)
#include "behind.moc"
