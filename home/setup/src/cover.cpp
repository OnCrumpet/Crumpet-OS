// cover PICTURE: goes on showing the setup's last page while the home screen or desktop starts
// for the first time. KWin is there within a second, but what runs in it takes a few more.
//
// It is the lowest of all, so whatever appears covers it, and nobody has to say when.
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
    explicit Cover(const QImage &picture)
        : m_picture(picture)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        QSizeF size = m_picture.size();
        size.scale(this->size(), Qt::KeepAspectRatioByExpanding);
        painter.drawImage(QRectF({}, size), m_picture);
        // For the checks of the whole system.
        if (!std::exchange(m_said, true))
            qInfo("The last page is under the windows.");
    }

private:
    QImage m_picture;
    bool m_said = false;
};

int main(int argc, char **argv)
{
    const QString file = argc == 2 ? QString::fromLocal8Bit(argv[1]) : QString();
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
    Cover cover(picture);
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
