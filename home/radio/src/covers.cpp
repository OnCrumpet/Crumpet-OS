#include "covers.h"
#include "../../photos/src/pictures.h"
#include "shows.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QProcess>
#include <QSaveFile>
#include <QTemporaryFile>
#include <QTimer>
#include <QUrl>

using namespace Qt::StringLiterals;

// As large as they are ever shown on a 4K screen, more or less.
static constexpr QSize largest(1000, 1000);
static constexpr qint64 mostKept = 200'000'000;

QString coverName(const QString &place, const QString &path, bool inside, bool keep, const QString &stamp)
{
    return QStringList{inside ? u"inside"_s : u"beside"_s, keep ? u"keep"_s : u"no"_s, place, stamp, path}.join(u'\n');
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

Covers::Covers(const QString &folder, const QString &helper, std::function<QStringList(const QString &)> wall) : m_folder(folder), m_helper(helper), m_wall(std::move(wall))
{
    m_known.setMaxCost(100 * 1024); // Kilobytes
    m_pool.setMaxThreadCount(3);
    QDir().mkpath(folder);
    m_pool.start([this] { clean(); }, 1'000'000'000);
}

Covers::~Covers()
{
    stop();
    m_pool.waitForDone();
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
    m_failed.clear(); // It may only have been away.
}

static QString codeOf(const QString &text) { return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex().first(40)); }

/// Each place has a folder of its own, so that it can go with the place.
static QString keptName(const QString &id) { return codeOf(id.section(u'\n', 2, 2)) + u'/' + codeOf(id) + u".jpg"_s; }

void Covers::keepOnly(const QStringList &places)
{
    // Those of podcasts belong to no place.
    QStringList stay{codeOf(u"web"_s)};
    for (const QString &place : places)
        stay << codeOf(place);
    const QMutexLocker locked(&m_lock); // What is written now looks afterwards whether its place is still there.
    m_kept = QSet<QString>(places.begin(), places.end()) << u"web"_s;
    for (const QString &folder : QDir(m_folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (!stay.contains(folder))
            QDir(m_folder + u'/' + folder).removeRecursively();
}

QQuickImageResponse *Covers::requestImageResponse(const QString &encoded, const QSize &wanted)
{
    const QString id = QUrl::fromPercentEncoding(encoded.section(u'#', 0, 0).toUtf8()); // Behind it is how often it was asked for
    auto *answer = new CoverAnswer(this, id, wanted.isEmpty() ? largest : wanted);
    // What was asked for last is what is on the screen now.
    m_pool.start(answer, ++m_asked);
    return answer;
}

QImage Covers::open(const QString &id, const QSize &wanted, const std::atomic_bool &unwanted)
{
    const QString place = id.section(u'\n', 2, 2), path = id.section(u'\n', 4), kept = m_folder + u'/' + keptName(id);
    const bool web = id.startsWith("web\n"_L1), inside = id.startsWith("inside\n"_L1), keep = id.section(u'\n', 1, 1) == "keep"_L1;
    const QString known = id + u'@' + QString::number(wanted.width());
    QString base;
    bool there = false, failed = false;
    {
        const QMutexLocker locked(&m_lock);
        if (const QImage *image = m_known.object(known))
            return *image;
        there = web || m_bases.contains(place);
        base = m_bases.value(place);
        failed = m_failed.contains(id);
    }
    QImage image;
    if (keep)
        image = photo::open(kept, largest, false, false);
    if (image.isNull() && there && !failed && !unwanted && !m_stop) {
        image = web ? fetch(path, unwanted) : make(base + path, inside, unwanted);
        if (image.isNull() && !unwanted && !m_stop) {
            const QMutexLocker locked(&m_lock);
            // The internet may only have been away.
            if (!web && m_bases.value(place) == base)
                m_failed << id;
        }
        if (keep && !image.isNull()) {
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

QImage Covers::fetch(const QString &address, const std::atomic_bool &unwanted)
{
    if (shows::safe(address) != address)
        return {};
    QNetworkAccessManager net; // Each thread needs its own.
    QNetworkReply *reply = askWebsite(net, address, 15'000'000, m_way);
    QEventLoop wait;
    QObject::connect(reply, &QNetworkReply::finished, &wait, &QEventLoop::quit);
    // One that sends a little now and then would keep others waiting.
    QElapsedTimer since;
    since.start();
    QTimer look;
    QObject::connect(&look, &QTimer::timeout, reply, [&] { if (unwanted || m_stop || since.elapsed() > 30000) reply->abort(); });
    look.start(100);
    if (!reply->isFinished())
        wait.exec();
    const QByteArray out = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
    QTemporaryFile file;
    if (out.isEmpty() || !file.open() || file.write(out) != out.size() || !file.flush())
        return {};
    return photo::open(file.fileName(), largest, false, false);
}

QImage Covers::make(const QString &path, bool inside, const std::atomic_bool &unwanted)
{
    if (!inside)
        return photo::open(path, largest, false, false);
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    QStringList line = m_wall(path.section(u'/', 0, -2));
    line << m_helper << u"picture"_s << path;
    const QString program = line.takeFirst();
    process.start(program, line, QIODevice::ReadOnly);
    QElapsedTimer since;
    since.start();
    QByteArray out;
    while (process.state() != QProcess::NotRunning && !process.waitForFinished(50)) {
        out += process.readAllStandardOutput();
        if (unwanted || m_stop || since.elapsed() > 20000 || out.size() > 40'000'000) {
            process.kill();
            process.waitForFinished(1000);
            return {};
        }
    }
    out += process.readAllStandardOutput();
    // photo::open takes files, and lets only the plain kinds of pictures through.
    QTemporaryFile file;
    if (out.isEmpty() || !file.open() || file.write(out) != out.size() || !file.flush())
        return {};
    return photo::open(file.fileName(), largest, false, false);
}
