// cover PICTURE [SHOWN]: goes on showing the setup's last page while the home screen or desktop starts
// for the first time. KWin is there within a second, but what runs in it takes a few more.
//
// It is the lowest of all, so whatever appears covers it, and nobody has to say when. SHOWN is a file
// that it makes once the page can be seen: what else starts would slow it down, and until then the
// screen is black.
#include "leaving.h"
#include <LayerShellQt/Window>
#include <QGuiApplication>
#include <QPainter>
#include <QRasterWindow>
#include <QTimer>
#include <utility>

class Cover : public QRasterWindow
{
public:
    Cover(const QImage &picture, const QString &shown)
        : m_picture(picture)
        , m_shown(shown)
    {
        // Else the arrow stands in the middle of a TV that has no mouse.
        setCursor(Qt::BlankCursor);
        // Seldom, as what starts meanwhile needs the processor.
        startTimer(600);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        QSizeF size = m_picture.size();
        size.scale(this->size(), Qt::KeepAspectRatioByExpanding);
        painter.drawImage(QRectF({}, size), m_picture);
        // A device that shows the same for half a minute could as well be stuck.
        const QRectF dots = place();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < 3; ++i) {
            painter.setBrush(QColor(255, 255, 255, i == m_step ? 230 : 70));
            painter.drawEllipse(QRectF(dots.x() + i * dots.height() * 2, dots.y(), dots.height(), dots.height()));
        }
        // For the checks of the whole system.
        if (std::exchange(m_said, true))
            return;
        qInfo("The last page is under the windows.");
        if (QFile file(m_shown); !m_shown.isEmpty() && !file.open(QIODevice::WriteOnly))
            qWarning("Could not say that the page is shown.");
    }

    void timerEvent(QTimerEvent *) override
    {
        m_step = (m_step + 1) % 3;
        update(place().toAlignedRect().adjusted(-1, -1, 1, 1));
    }

private:
    /// Of the three dots, in the middle and near the bottom.
    QRectF place() const
    {
        const double size = height() / 60.0;
        return {(width() - size * 5) / 2, height() * 0.88, size * 5, size};
    }

    int m_step = 0;
    QImage m_picture;
    QString m_shown;
    bool m_said = false;
};

int main(int argc, char **argv)
{
    const QString file = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
    // Every later start.
    if (!QFile::exists(file))
        return 0;
    qputenv("QT_QPA_PLATFORM", "wayland");
    QGuiApplication app(argc, argv);
    const QImage picture = leaving::load(file);
    // Only once: signing in again must not look like the end of the setup.
    QFile::remove(file);
    if (picture.isNull())
        return 0;
    Cover cover(picture, argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString());
    auto *layer = LayerShellQt::Window::get(&cover);
    using Layer = LayerShellQt::Window;
    layer->setScope(QStringLiteral("crumpet-cover"));
    layer->setLayer(Layer::LayerBackground);
    layer->setAnchors(Layer::Anchors(Layer::AnchorTop | Layer::AnchorBottom | Layer::AnchorLeft | Layer::AnchorRight));
    layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
    layer->setExclusiveZone(-1);
    cover.show();
    // By then something else is in front of it, or something is wrong that this should not hide.
    QTimer::singleShot(180'000, &app, &QCoreApplication::quit);
    return app.exec();
}
