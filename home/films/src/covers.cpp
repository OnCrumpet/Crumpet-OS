#include "covers.h"
#include "../../photos/src/pictures.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QProcess>
#include <QSaveFile>
#include <QUrl>

using namespace Qt::StringLiterals;

// As large as they are ever shown on a 4K screen, more or less.
static constexpr QSize poster(600, 900), still(800, 450);
static constexpr qint64 mostKept = 400'000'000;

QString coverOf(const QString &place, const QString &path, bool film, bool keep, const QString &stamp)
{
    return QStringList{film ? u"film"_s : u"picture"_s, keep ? u"keep"_s : u"no"_s, place, stamp, path}.join(u'\n');
}

class CoverAnswer : public QQuickImageResponse, public QRunnable
{
public:
    CoverAnswer(Covers *covers, const QString &id, const QSize &wanted) : m_covers(covers), m_id(id), m_wanted(wanted) { setAutoDelete(false); }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    QString errorString() const override { return m_image.isNull() ? u"There is no picture"_s : QString(); }
    void cancel() override { m_unwanted = true; }
    void run() override
    {
        if (!m_unwanted)
            m_image = m_covers->open(m_id, m_wanted, m_unwanted);
        Q_EMIT finished();
    }
private:
    Covers *m_covers;
    const QString m_id;
    const QSize m_wanted;
    QImage m_image;
    std::atomic_bool m_unwanted = false;
};

Covers::Covers(const QString &folder) : m_folder(folder)
{
    m_known.setMaxCost(160 * 1024); // Kilobytes
    m_quick.setMaxThreadCount(4);
    m_slow.setMaxThreadCount(qBound(1, QThread::idealThreadCount() / 2, 2));
    QDir().mkpath(folder);
    m_slow.start([this] { clean(); }, 1'000'000'000);
}

Covers::~Covers()
{
    stop();
    m_quick.waitForDone();
    m_slow.waitForDone();
}

void Covers::stop() { m_stop = true; }

bool Covers::wait(int time)
{
    QElapsedTimer since;
    since.start();
    return m_quick.waitForDone(time) && m_slow.waitForDone(qMax(0, time - int(since.elapsed())));
}

/// The oldest ones go when it gets too much. They come again when they are looked at.
void Covers::clean() const
{
    QFileInfoList files;
    for (QDirIterator all(m_folder, QDir::Files, QDirIterator::Subdirectories); all.hasNext();)
        files << all.nextFileInfo();
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() > b.lastModified(); });
    qint64 all = 0;
    for (const QFileInfo &file : files)
        if ((all += file.size()) > mostKept)
            QFile::remove(file.filePath());
}

void Covers::setBase(const QString &place, const QString &base)
{
    const QMutexLocker locked(&m_lock);
    m_bases[place] = base;
    m_failed.clear(); // It may only have been away, also when it is in the same place as before.
}

static QString codeOf(const QString &text) { return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex().first(40)); }

/// Each place has a folder of its own, so that it can go with the place.
static QString keptName(const QString &id) { return codeOf(id.section(u'\n', 2, 2)) + u'/' + codeOf(id) + u".jpg"_s; }

void Covers::keepOnly(const QStringList &places)
{
    QStringList stay;
    for (const QString &place : places)
        stay << codeOf(place);
    const QMutexLocker locked(&m_lock); // What is written now looks afterwards whether its place is still there.
    m_kept = QSet<QString>(places.begin(), places.end());
    for (const QString &folder : QDir(m_folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (!stay.contains(folder))
            QDir(m_folder + u'/' + folder).removeRecursively();
}

QQuickImageResponse *Covers::requestImageResponse(const QString &encoded, const QSize &wanted)
{
    const QString id = QUrl::fromPercentEncoding(encoded.section(u'#', 0, 0).toUtf8()); // Behind it is how often it was asked for
    auto *answer = new CoverAnswer(this, id, wanted.isEmpty() ? poster : wanted);
    const bool slow = id.startsWith("film\n"_L1) && !QFileInfo::exists(m_folder + u'/' + keptName(id));
    // What was asked for last is what is on the screen now.
    (slow ? m_slow : m_quick).start(answer, ++m_asked);
    return answer;
}

QImage Covers::open(const QString &id, const QSize &wanted, const std::atomic_bool &unwanted)
{
    const QString place = id.section(u'\n', 2, 2), path = id.section(u'\n', 4), kept = m_folder + u'/' + keptName(id);
    const bool film = id.startsWith("film\n"_L1), keep = id.section(u'\n', 1, 1) == "keep"_L1;
    const QString known = id + u'@' + QString::number(wanted.width());
    QString base;
    bool there = false, failed = false;
    {
        const QMutexLocker locked(&m_lock);
        if (const QImage *image = m_known.object(known))
            return *image;
        there = m_bases.contains(place);
        base = m_bases.value(place);
        failed = m_failed.contains(id);
    }
    QImage image;
    if (keep)
        image = photo::open(kept, film ? still : poster, false, false);
    if (image.isNull() && there && !failed && !unwanted && !m_stop) {
        image = make(base + path, film, unwanted);
        if (image.isNull() && !unwanted && !m_stop) {
            const QMutexLocker locked(&m_lock);
            if (m_bases.value(place) == base)
                m_failed << id;
        }
        // One that is still being copied here is another one every few seconds.
        const bool settled = !film || qAbs(QFileInfo(base + path).lastModified().secsTo(QDateTime::currentDateTime())) > 20;
        if (keep && settled && !image.isNull()) {
            // Whole or not at all: a half one would be shown for ever.
            QDir().mkpath(kept.section(u'/', 0, -2));
            QSaveFile file(kept);
            if (file.open(QIODevice::WriteOnly) && image.convertToFormat(QImage::Format_RGB32).save(&file, "jpg", 88))
                file.commit();
            const QMutexLocker locked(&m_lock);
            if (!m_kept.contains(place))
                QFile::remove(kept);
        }
    }
    if (image.isNull())
        return {};
    const QSize fit = image.size().scaled(wanted, Qt::KeepAspectRatioByExpanding);
    if (fit.width() < image.width())
        image = image.scaled(fit, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const QMutexLocker locked(&m_lock);
    m_known.insert(known, new QImage(image), qMax(1, int(image.sizeInBytes() / 1024)));
    return image;
}

/// How light it is, from 0 to 255.
static int lightOf(const QImage &image)
{
    const QImage small = image.scaled(16, 9, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_Grayscale8);
    int all = 0;
    for (int y = 0; y < small.height(); ++y)
        for (int x = 0; x < small.width(); ++x)
            all += small.constScanLine(y)[x];
    return all / qMax(1, small.width() * small.height());
}

QImage Covers::make(const QString &path, bool film, const std::atomic_bool &unwanted)
{
    if (!film)
        return photo::open(path, poster, false, false);
    QElapsedTimer since;
    since.start();
    QImage best;
    int light = -1;
    // Films begin with black and with names. One that is shorter gives nothing for the first of these.
    // A program of its own opens it, as Photos does: a broken file stops that one and not this.
    for (const char *second : {"300", "60", "8", "0"}) {
        QProcess process;
        process.setStandardErrorFile(QProcess::nullDevice());
        process.start(u"/usr/bin/ffmpeg"_s, {u"-nostdin"_s, u"-v"_s, u"error"_s, u"-threads"_s, u"1"_s, u"-ss"_s, QString::fromLatin1(second), u"-i"_s, u"file:"_s + path,
            u"-map"_s, u"0:v:0"_s, u"-frames:v"_s, u"1"_s, u"-vf"_s, u"scale=%1:%2:force_original_aspect_ratio=decrease"_s.arg(still.width()).arg(still.height()),
            u"-c:v"_s, u"png"_s, u"-f"_s, u"image2pipe"_s, u"-"_s}, QIODevice::ReadOnly);
        QByteArray out;
        while (process.state() != QProcess::NotRunning && !process.waitForFinished(50)) {
            out += process.readAllStandardOutput();
            if (unwanted || m_stop || since.elapsed() > 40000) {
                process.kill();
                process.waitForFinished(1000);
                return unwanted || m_stop ? QImage() : best;
            }
        }
        out += process.readAllStandardOutput();
        const QImage image = QImage::fromData(out, "png");
        if (image.isNull())
            continue;
        if (const int now = lightOf(image); now > light) {
            light = now;
            best = image;
        }
        if (light > 30)
            break;
    }
    return best;
}
