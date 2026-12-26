#include "pictures.h"
#include <QCache>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QImageReader>
#include <QMutex>
#include <QProcess>
#include <QQuickAsyncImageProvider>
#include <QRunnable>
#include <QThreadPool>
#include <QTransform>
#include <QUrl>
#include <atomic>
#include <cstring>

using namespace Qt::StringLiterals;

namespace {

/// Runs a program that opens the file for us, and gives what it wrote. Whatever is wrong with a
/// file from someone else's stick, it is that program that stops, or is stopped, and not this one.
QByteArray ask(const QString &program, const QStringList &words, const std::atomic_bool &stop)
{
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(program, words, QIODevice::ReadOnly);
    QByteArray out;
    QElapsedTimer since;
    since.start();
    while (process.state() != QProcess::NotRunning && !process.waitForFinished(50)) {
        out += process.readAllStandardOutput();
        if (stop || since.elapsed() > 30000) {
            process.kill();
            process.waitForFinished();
            return {};
        }
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return {};
    return out + process.readAllStandardOutput();
}

QImage fromHelper(const QString &path, QSize bound, bool cover, const std::atomic_bool &stop)
{
    const QByteArray raw = ask(QStringLiteral(HELPER), {u"photo"_s, path, QString::number(bound.width()), QString::number(bound.height()), cover ? u"cover"_s : u"fit"_s}, stop);
    qint32 size[3]; // Width, height and QImage's format, then the bytes of the lines.
    if (raw.size() < qsizetype(sizeof size))
        return {};
    std::memcpy(size, raw.constData(), sizeof size);
    if (size[0] < 1 || size[1] < 1 || size[0] > 20000 || size[1] > 20000 || (size[2] != QImage::Format_RGB32 && size[2] != QImage::Format_ARGB32_Premultiplied)
        || raw.size() - qsizetype(sizeof size) != qsizetype(size[0]) * size[1] * 4)
        return {};
    return QImage(reinterpret_cast<const uchar *>(raw.constData()) + sizeof size, size[0], size[1], size[0] * 4, QImage::Format(size[2])).copy();
}

QImage fromVideo(const QString &path, QSize bound, bool cover, const std::atomic_bool &stop)
{
    const QString scale = u"scale=%1:%2:force_original_aspect_ratio=%3"_s.arg(bound.width()).arg(bound.height()).arg(cover ? u"increase"_s : u"decrease"_s);
    // The very first picture is often black or shaken. One of less than a second has no other.
    for (const char *second : {"1", "0"}) {
        const QByteArray picture = ask(u"/usr/bin/ffmpeg"_s, {u"-nostdin"_s, u"-v"_s, u"error"_s, u"-threads"_s, u"1"_s, u"-ss"_s, QString::fromLatin1(second),
            u"-i"_s, u"file:"_s + path, u"-map"_s, u"0:v:0"_s, u"-frames:v"_s, u"1"_s, u"-vf"_s, scale, u"-c:v"_s, u"png"_s, u"-f"_s, u"image2pipe"_s, u"-"_s}, stop);
        if (!picture.isEmpty() || stop)
            return QImage::fromData(picture, "png");
    }
    return {};
}

class Answer : public QQuickImageResponse, public QRunnable
{
public:
    Answer(const QString &id, QSize bound, bool small, QCache<QString, QImage> *kept, QMutex *lock)
        : m_id(id), m_bound(bound), m_small(small), m_kept(kept), m_lock(lock) { setAutoDelete(false); }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    QString errorString() const override { return m_image.isNull() ? u"It cannot be opened"_s : QString(); }
    void cancel() override { m_stop = true; }
    void run() override
    {
        // The place of an image that is no longer wanted is taken by the next at once.
        if (!m_stop)
            open();
        Q_EMIT finished();
    }
private:
    void open()
    {
        const QString key = m_small ? m_id + u'@' + QString::number(m_bound.width()) : QString();
        if (m_small) {
            const QMutexLocker locked(m_lock);
            if (const QImage *known = m_kept->object(key)) {
                m_image = *known;
                return;
            }
        }
        const int turn = m_id.section(u'/', 0, 0).toInt();
        const QString path = QUrl::fromPercentEncoding(m_id.section(u'/', 1).toUtf8());
        const bool video = path.startsWith("video:"_L1);
        const QSize bound = turn % 2 ? m_bound.transposed() : m_bound;
        m_image = video ? fromVideo(path.mid(6), bound, m_small, m_stop) : photo::open(path, bound, m_small, false);
        if (m_image.isNull() && !video && !m_stop)
            m_image = fromHelper(path, bound, m_small, m_stop);
        if (turn && !m_image.isNull())
            m_image = m_image.transformed(QTransform().rotate(90 * turn));
        if (m_small && !m_image.isNull()) {
            const QMutexLocker locked(m_lock);
            m_kept->insert(key, new QImage(m_image), int(m_image.sizeInBytes() / 1024));
        }
    }
    QString m_id;
    QSize m_bound;
    bool m_small;
    QCache<QString, QImage> *m_kept;
    QMutex *m_lock;
    QImage m_image;
    std::atomic_bool m_stop = false;
};

class Photos : public QQuickAsyncImageProvider
{
public:
    explicit Photos(bool small) : m_small(small)
    {
        // Three large ones at once is the photo, the next and the one before. More would be a lot
        // of memory for a TV box.
        m_pool.setMaxThreadCount(small ? qBound(1, QThread::idealThreadCount() - 1, 4) : 2);
        // Only kept while the app is open, in kilobytes: nothing of a visitor's stick stays here.
        m_kept.setMaxCost(160 * 1024);
    }
    ~Photos() override { m_pool.waitForDone(); }
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &wanted) override
    {
        auto *answer = new Answer(id, wanted.isEmpty() ? QSize(1920, 1080) : wanted, m_small, &m_kept, &m_lock);
        // What was asked for last is what is on the screen now.
        m_pool.start(answer, ++m_asked);
        return answer;
    }
private:
    bool m_small;
    int m_asked = 0;
    QThreadPool m_pool;
    QMutex m_lock;
    QCache<QString, QImage> m_kept;
};

}

QImage photo::whole(const QString &path, int turn, QSize bound)
{
    const std::atomic_bool stop = false;
    if (turn % 2)
        bound.transpose();
    QImage image = photo::open(path, bound, true, false);
    if (image.isNull())
        image = fromHelper(path, bound, true, stop);
    return turn && !image.isNull() ? image.transformed(QTransform().rotate(90 * turn)) : image;
}

void photo::provideTo(QQmlEngine *engine)
{
    engine->addImageProvider(u"photo"_s, new Photos(false));
    engine->addImageProvider(u"thumb"_s, new Photos(true));
}
