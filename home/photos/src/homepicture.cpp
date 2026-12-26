#include "homepicture.h"
#include "../../src/behind.h"
#include "pictures.h"
#include <QDir>
#include <QGuiApplication>
#include <QPointer>
#include <QSaveFile>
#include <QScreen>
#include <QThreadPool>

void HomePicture::use(const QString &path, int turn)
{
    if (std::exchange(m_busy, true)) {
        m_next = [this, path, turn] { use(path, turn); };
        return;
    }
    // As large as the screen, or as a 4K one where nothing says how large it is.
    const QScreen *screen = QGuiApplication::primaryScreen();
    const QSize most(3840, 2160), real = screen ? screen->size() * screen->devicePixelRatio() : most;
    const QSize size = real.isEmpty() ? most : real.boundedTo(most);
    QThreadPool::globalInstance()->start([me = QPointer(this), path, turn, size] {
        // Opened as every photo here, a strange one in the small program.
        const QImage photo = photo::whole(path, turn, size);
        // Painted anew, as Qt also writes down the notes that came with a photo.
        QImage clean(photo.size(), QImage::Format_RGB32);
        clean.fill(Qt::black);
        if (!photo.isNull())
            QPainter(&clean).drawImage(0, 0, photo);
        QSaveFile file(behind::file());
        const bool well = !photo.isNull() && QDir().mkpath(behind::folder()) && file.open(QIODevice::WriteOnly) && clean.save(&file, "jpg", 90) && file.commit();
        QMetaObject::invokeMethod(qApp, [me, well] {
            if (!me)
                return;
            me->m_busy = false;
            if (const auto next = std::exchange(me->m_next, {}))
                next();
            else
                Q_EMIT me->done(well);
        });
    });
}
