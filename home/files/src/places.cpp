#include "places.h"
#include "names.h"
#include "network.h"
#include <QLocale>
#include <QMimeDatabase>
#include <QPointer>
#include <QStorageInfo>
#include <QThreadPool>

using namespace Qt::StringLiterals;

// Phones put what they send into these, see remote/.
static const QString fromPhones = u"/From phones"_s;

Places::Places(Network *network, QObject *parent) : QObject(parent), m_network(network)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(500);
    connect(&m_soon, &QTimer::timeout, this, &Places::look);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Places::soon);
    connect(&m_drives, &Drives::changed, this, &Places::look);
    connect(&m_drives, &Drives::cannotOpen, this, [this](const QString &name) { Q_EMIT cannotOpen(name); });
    connect(network, &Network::changed, this, &Places::look);
    look();
}

QString Places::nameOf(const QString &address) const { return names::of(address); }
QString Places::folderOf(const QString &path) const { return QFileInfo(path).path(); }

QVariantList Places::targets() const
{
    QVariantList list;
    for (const names::Known &one : names::known())
        list << QVariantMap{{u"path"_s, QStandardPaths::writableLocation(one.where)}, {u"name"_s, one.name}, {u"sign"_s, one.sign}};
    list << QVariantMap{{u"path"_s, names::home()}, {u"name"_s, names::of(names::home())}, {u"sign"_s, u"folder"_s}};
    const auto net = m_network->folders();
    for (const QVariant &one : net)
        list << QVariantMap{{u"path"_s, one.toMap()[u"path"_s]}, {u"name"_s, one.toMap()[u"name"_s]}, {u"about"_s, one.toMap()[u"about"_s]}, {u"sign"_s, u"computer"_s}};
    return list;
}

void Places::look()
{
    const int number = ++m_looks;
    QVariantList net = m_network->folders(), sticks;
    for (QVariant &one : net) {
        QVariantMap card = one.toMap();
        card.insert({{u"sign"_s, u"folder"_s}, {u"kind"_s, u"net"_s}});
        one = card;
    }
    net << QVariantMap{{u"path"_s, u"smb:/"_s}, {u"name"_s, tr("Find a shared folder")}, {u"about"_s, tr("On a computer or a network drive at home")}, {u"sign"_s, u"computer"_s}, {u"kind"_s, u"find"_s}};
    const auto drives = m_drives.list();
    for (const Drive &one : drives)
        sticks << QVariantMap{{u"path"_s, one.path}, {u"name"_s, one.name}, {u"about"_s, QString()}, {u"sign"_s, u"drive"_s}, {u"kind"_s, u"folder"_s}};

    QThreadPool::globalInstance()->start([this, alive = QPointer(this), number, net, sticks] {
        const auto said = [](qsizetype count) { return count ? QLocale().toString(count) : tr("Empty"); };
        const auto countOf = [said](const QString &path) { return said(QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size()); };
        QVariantList device;
        QStringList watched;
        QList<disk::Entry> latest;
        const QDateTime since = QDateTime::currentDateTime().addDays(-14);
        for (const names::Known &one : names::known()) {
            const QString path = QStandardPaths::writableLocation(one.where);
            // Without such a folder of its own it is the home folder, which has a card already.
            if (path == names::home())
                continue;
            QDir().mkpath(path);
            device << QVariantMap{{u"path"_s, path}, {u"name"_s, one.name}, {u"about"_s, countOf(path)}, {u"sign"_s, one.sign}, {u"kind"_s, u"folder"_s}};
            for (const QString &from : {path, path + fromPhones}) {
                if (!QFileInfo(from).isDir())
                    continue;
                watched << from;
                const auto all = disk::list(from, false);
                for (const disk::Entry &file : all)
                    if (!file.folder && file.arrived.isValid() && file.arrived > since && !file.name.endsWith(".part"_L1) && !file.name.endsWith(".crdownload"_L1))
                        latest << file;
            }
        }
        device << QVariantMap{{u"path"_s, names::home()}, {u"name"_s, names::of(names::home())}, {u"about"_s, QString()}, {u"sign"_s, u"folder"_s}, {u"kind"_s, u"folder"_s}};
        device << QVariantMap{{u"path"_s, names::bin}, {u"name"_s, names::of(names::bin)}, {u"about"_s, said(disk::bin().size())}, {u"sign"_s, u"bin"_s}, {u"kind"_s, u"folder"_s}};
        std::sort(latest.begin(), latest.end(), [](const auto &a, const auto &b) { return a.arrived > b.arrived; });
        QVariantList files;
        const QMimeDatabase types;
        for (const disk::Entry &file : std::as_const(latest).first(qMin(latest.size(), 10))) {
            const QString type = types.mimeTypeForFile(file.name, QMimeDatabase::MatchExtension).name();
            const bool picture = type.startsWith("image/"_L1), video = type.startsWith("video/"_L1);
            files << QVariantMap{{u"path"_s, file.path}, {u"name"_s, file.name}, {u"about"_s, QLocale().formattedDataSize(file.size, 1, QLocale::DataSizeSIFormat)},
                {u"sign"_s, picture ? u"photos"_s : video ? u"film"_s : type.startsWith("audio/"_L1) ? u"music"_s : u"file"_s},
                {u"kind"_s, u"file"_s}, {u"picture"_s, picture || video}, {u"video"_s, video}};
        }
        const QStorageInfo disk(names::home());
        const QString room = tr("%1 of %2 free").arg(QLocale().formattedDataSize(disk.bytesAvailable(), 0, QLocale::DataSizeSIFormat), QLocale().formattedDataSize(disk.bytesTotal(), 0, QLocale::DataSizeSIFormat));
        QMetaObject::invokeMethod(qApp, [this, alive, number, net, sticks, device, files, watched, room] {
            if (!alive || number != m_looks)
                return;
            QVariantList rows;
            const auto add = [&rows](const QString &id, const QString &name, const QVariantList &cards) {
                if (!cards.isEmpty())
                    rows << QVariantMap{{u"id"_s, id}, {u"name"_s, name}, {u"cards"_s, cards}};
            };
            add(u"latest"_s, tr("Arrived lately"), files);
            add(u"device"_s, tr("On this device"), device);
            add(u"net"_s, tr("Home network"), net);
            add(u"drives"_s, tr("Plugged in"), sticks);
            for (const QString &path : watched)
                if (!m_watcher.directories().contains(path))
                    m_watcher.addPath(path);
            if (rows != m_rows || room != m_room) {
                m_rows = rows;
                m_room = room;
                Q_EMIT changed();
            }
        });
    });
}
