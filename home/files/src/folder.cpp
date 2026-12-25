#include "folder.h"
#include "names.h"
#include "network.h"
#include <KIO/ListJob>
#include <QCollator>
#include <QLocale>
#include <QMimeDatabase>
#include <QSettings>
#include <QThreadPool>

using namespace Qt::StringLiterals;

Network *Folder::s_network = nullptr;

static QSettings &settings()
{
    static QSettings all(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-files.conf"_s, QSettings::IniFormat);
    return all;
}

Folder::Folder(QObject *parent) : QAbstractListModel(parent)
{
    // A download changes its folder many times in a second.
    m_soon.setSingleShot(true);
    m_soon.setInterval(400);
    connect(&m_soon, &QTimer::timeout, this, &Folder::read);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { if (!m_soon.isActive()) m_soon.start(); });
}

Folder::~Folder()
{
    if (m_job)
        m_job->kill();
}

QString Folder::order() const { return settings().value("order", u"name"_s).toString(); }
void Folder::setOrder(const QString &order) { settings().setValue("order", order); read(); }
bool Folder::hidden() const { return settings().value("hidden", false).toBool(); }
void Folder::setHidden(bool hidden) { settings().setValue("hidden", hidden); read(); }

QString Folder::title() const { return names::of(m_path); }

bool Folder::takes() const
{
    if (m_path.isEmpty() || m_path == names::bin || !m_trouble.isEmpty())
        return false;
    // Not where the computers of the network are listed, nor the shared folders of one.
    if (names::isNet(m_path))
        return !QUrl(m_path).path().section(u'/', 1, 1).isEmpty();
    // Sticks are only opened for reading.
    return m_path == names::home() || m_path.startsWith(names::home() + u'/') || QFileInfo(m_path).isWritable();
}

void Folder::open(const QString &path)
{
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    m_path = path;
    m_trouble.clear();
    m_wantsPassword = false;
    beginResetModel();
    m_items.clear();
    endResetModel();
    chooseNone();
    Q_EMIT opened();
    read();
    if (!names::isNet(path))
        m_watcher.addPath(path == names::bin ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/Trash/files"_s : path);
}

void Folder::close()
{
    ++m_reading;
    if (m_job)
        m_job->kill();
    m_soon.stop();
    if (!m_watcher.directories().isEmpty())
        m_watcher.removePaths(m_watcher.directories());
    m_path.clear();
}

void Folder::again() { if (!m_path.isEmpty()) read(); }

void Folder::read()
{
    if (m_path.isEmpty())
        return;
    const int number = ++m_reading;
    m_looking = true;
    Q_EMIT changed();
    if (names::isNet(m_path)) {
        s_network->reach(m_path, this, [this, number] {
            if (number == m_reading)
                readNet();
        });
        return;
    }
    // A disk that sleeps or a full folder takes a while.
    QThreadPool::globalInstance()->start([this, alive = QPointer(this), number, path = m_path, hidden = hidden()] {
        QList<Thing> things;
        disk::Result result;
        if (path == names::bin) {
            const auto all = disk::bin();
            for (const disk::Binned &one : all)
                things << Thing{{one.path, QFileInfo(one.from).fileName(), one.folder, one.size, one.when, one.when}, QFileInfo(one.from).path()};
        } else {
            const auto all = disk::list(path, hidden, &result);
            for (const disk::Entry &one : all)
                things << Thing{one, {}};
        }
        QMetaObject::invokeMethod(qApp, [this, alive, number, things, result] {
            if (!alive || number != m_reading)
                return;
            fill(things, result ? QString() : result.why == disk::Why::Gone ? tr("It is not there any more.") : result.why == disk::Why::NotAllowed ? tr("It is not allowed there.") : result.detail);
        });
    });
}

void Folder::readNet()
{
    if (m_job)
        m_job->kill();
    const QString path = m_path;
    auto *job = KIO::listDir(s_network->full(path), KIO::HideProgressInfo);
    Network::quietly(job);
    m_job = job;
    const auto things = std::make_shared<QList<Thing>>();
    connect(job, &KIO::ListJob::entries, this, [this, path, things](KIO::Job *, const KIO::UDSEntryList &list) {
        for (const KIO::UDSEntry &one : list) {
            const QString name = one.stringValue(KIO::UDSEntry::UDS_NAME);
            // What another computer calls a file is not to lead anywhere else.
            if (name.isEmpty() || name == "."_L1 || name == ".."_L1 || name.contains(u'/') || (name.startsWith(u'.') && !hidden()))
                continue;
            QUrl url(path);
            if (const QUrl own(one.stringValue(KIO::UDSEntry::UDS_URL)); own.scheme() == "smb"_L1) {
                url = own;
            } else {
                url.setPath((url.path().endsWith(u'/') ? url.path() : url.path() + u'/') + name, QUrl::DecodedMode);
            }
            const qint64 changed = one.numberValue(KIO::UDSEntry::UDS_MODIFICATION_TIME, 0);
            *things << Thing{{url.toString(QUrl::FullyEncoded | QUrl::RemoveUserInfo), url.host() == QUrl(path).host() ? name : names::of(url.toString()), one.isDir(),
                qMax(0LL, one.numberValue(KIO::UDSEntry::UDS_SIZE, 0)), changed > 0 ? QDateTime::fromSecsSinceEpoch(changed) : QDateTime(), {}}, {}};
        }
        // Computers answer one after the other, the last after ten seconds.
        if (QUrl(path).host().isEmpty() && !things->isEmpty()) {
            fill(*things);
            m_looking = true;
            Q_EMIT changed();
        }
    });
    connect(job, &KJob::result, this, [this, path, things](KJob *job) {
        m_job = nullptr;
        m_wantsPassword = Network::wantsPassword(job);
        if (!job->error())
            s_network->remember(path);
        else
            s_network->lost(path);
        fill(*things, job->error() ? Network::trouble(job, path) : QString());
    });
}

void Folder::fill(QList<Thing> things, const QString &trouble)
{
    if (m_onlyFolders)
        things.removeIf([](const Thing &one) { return !one.entry.folder; });
    QCollator names;
    names.setNumericMode(true);
    names.setCaseSensitivity(Qt::CaseInsensitive);
    // What was deleted last is what someone comes back for.
    const QString by = m_path == names::bin ? u"new"_s : order();
    std::stable_sort(things.begin(), things.end(), [&](const Thing &a, const Thing &b) {
        if (a.entry.folder != b.entry.folder && m_path != names::bin)
            return a.entry.folder;
        if (by == "new"_L1 && a.entry.changed != b.entry.changed)
            return a.entry.changed > b.entry.changed;
        if (by == "size"_L1 && a.entry.size != b.entry.size)
            return a.entry.size > b.entry.size;
        return names.compare(a.entry.name, b.entry.name) < 0;
    });
    m_looking = false;
    m_trouble = trouble;
    beginResetModel();
    m_items = things;
    endResetModel();
    QSet<QString> left;
    for (const Thing &one : std::as_const(m_items))
        if (m_chosen.contains(one.entry.path))
            left << one.entry.path;
    m_chosen = left;
    Q_EMIT changed();
    Q_EMIT chosenChanged();
    Q_EMIT filled();
}

QVariant Folder::data(const QModelIndex &index, int role) const
{
    if (role == Chosen)
        return m_chosen.contains(m_items.value(index.row()).entry.path);
    return role == Item ? at(index.row()) : QVariant();
}

QVariantMap Folder::at(int index) const
{
    if (index < 0 || index >= m_items.size())
        return {};
    const auto &[one, from] = m_items[index];
    static const QMimeDatabase types;
    const QString type = one.folder ? QString() : types.mimeTypeForFile(one.name, QMimeDatabase::MatchExtension).name();
    const bool picture = type.startsWith("image/"_L1), video = type.startsWith("video/"_L1), net = names::isNet(one.path);
    const QString own = names::own(one.path);
    return {{u"path"_s, one.path}, {u"name"_s, own.isEmpty() ? one.name : own}, {u"folder"_s, one.folder},
        {u"sign"_s, one.folder ? net && QUrl(one.path).path().size() < 2 ? u"computer"_s : u"folder"_s : picture ? u"photos"_s : video ? u"film"_s : type.startsWith("audio/"_L1) ? u"music"_s : u"file"_s},
        {u"size"_s, one.folder ? QString() : QLocale().formattedDataSize(one.size, 1, QLocale::DataSizeSIFormat)},
        {u"when"_s, one.changed.isValid() ? QLocale().toString(one.changed, QLocale::ShortFormat) : QString()},
        {u"from"_s, from.isEmpty() ? QString() : names::of(from)},
        // From the network they would come whole, only to be shown small.
        {u"picture"_s, (picture || video) && !net}, {u"video"_s, video},
        // Others look for these, so they stay where they are.
        {u"fixed"_s, !own.isEmpty()}};
}

int Folder::indexOf(const QString &path) const
{
    for (qsizetype i = 0; i < m_items.size(); ++i)
        if (m_items[i].entry.path == path)
            return int(i);
    return -1;
}

QString Folder::above() const
{
    if (names::isNet(m_path)) {
        QUrl url(m_path);
        if (url.path().size() > 1) {
            url.setPath(url.path().section(u'/', 0, -2, url.path().endsWith(u'/') ? QString::SectionSkipEmpty | QString::SectionIncludeLeadingSep : QString::SectionDefault));
            return url.toString(QUrl::FullyEncoded);
        }
        return {};
    }
    if (m_path == names::bin || m_path == names::home() || !names::own(m_path).isEmpty() || !m_path.startsWith(names::home() + u'/'))
        return {};
    return QFileInfo(m_path).path();
}

void Folder::choose(int index)
{
    if (index < 0 || index >= m_items.size() || !names::own(m_items[index].entry.path).isEmpty())
        return;
    const QString path = m_items[index].entry.path;
    if (!m_chosen.remove(path))
        m_chosen << path;
    Q_EMIT dataChanged(this->index(index), this->index(index), {Chosen});
    Q_EMIT chosenChanged();
}

void Folder::chooseAll()
{
    for (const Thing &one : std::as_const(m_items))
        if (names::own(one.entry.path).isEmpty())
            m_chosen << one.entry.path;
    if (!m_items.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Chosen});
    Q_EMIT chosenChanged();
}

void Folder::chooseNone()
{
    m_chosen.clear();
    if (!m_items.isEmpty())
        Q_EMIT dataChanged(index(0), index(count() - 1), {Chosen});
    Q_EMIT chosenChanged();
}

QStringList Folder::chosen() const
{
    QStringList all; // As they are in the list.
    for (const Thing &one : m_items)
        if (m_chosen.contains(one.entry.path))
            all << one.entry.path;
    return all;
}

QString Folder::chosenSize() const
{
    qint64 bytes = 0;
    for (const Thing &one : m_items)
        if (m_chosen.contains(one.entry.path)) {
            if (one.entry.folder) // What is in it was not looked at.
                return {};
            bytes += one.entry.size;
        }
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat);
}
