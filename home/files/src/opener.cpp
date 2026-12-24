#include "opener.h"
#include "names.h"
#include "network.h"
#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QHostInfo>
#include <QMimeDatabase>

using namespace Qt::StringLiterals;

void Opener::open(const QString &address)
{
    if (!names::isNet(address)) {
        openHere(address);
        return;
    }
    // KDE marks a computer that it found by itself (WS-Discovery) with an ending on its name. Listing
    // understands it, but opening for kio-fuse does not follow where that leads: every read fails.
    constexpr auto found = ".kio-discovery-wsd"_L1;
    QUrl url = m_network->full(address);
    if (!url.host().endsWith(found)) {
        mount(url, address);
        return;
    }
    const QString name = url.host().chopped(found.size());
    QHostInfo::lookupHost(name + ".local"_L1, this, [this, url, name, address](const QHostInfo &info) mutable {
        // In the order in which KDE tries them.
        url.setHost(info.error() == QHostInfo::NoError && !info.addresses().isEmpty() ? QString(name + ".local"_L1) : name);
        mount(url, address);
    });
}

void Opener::mount(const QUrl &url, const QString &address)
{
    // Most apps know nothing of the network. kio-fuse, which comes with Plasma, shows them the file
    // as if it was here, and fetches only what is being played.
    auto call = QDBusMessage::createMethodCall(u"org.kde.KIOFuse"_s, u"/org/kde/KIOFuse"_s, u"org.kde.KIOFuse.VFS"_s, u"mountUrl"_s);
    call << url.toString(QUrl::FullyEncoded);
    auto *wait = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 30000), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, wait, address] {
        wait->deleteLater();
        const QDBusPendingReply<QString> reply = *wait;
        if (reply.isError() || reply.value().isEmpty())
            Q_EMIT told(tr("“%1” cannot be opened from there. Copy it to this device first.").arg(names::of(address)));
        else
            openHere(reply.value());
    });
}

void Opener::openHere(const QString &path)
{
    const QString type = QMimeDatabase().mimeTypeForFile(path, names::isNet(path) ? QMimeDatabase::MatchExtension : QMimeDatabase::MatchDefault).name();
    // A program is not started from here, only what an app can show. Nor in a terminal, which a
    // remote cannot use.
    const auto apps = KApplicationTrader::queryByMimeType(type, [](const KService::Ptr &app) {
        return !app->terminal() && !app->noDisplay() && app->desktopEntryName() != "io.github.oncrumpet.files"_L1;
    });
    if (apps.isEmpty() || type == "application/x-desktop"_L1 || type == "application/x-executable"_L1) {
        Q_EMIT told(tr("No app here can open “%1”.").arg(QFileInfo(path).fileName()));
        return;
    }
    const KService::Ptr app = apps.first();
    auto *job = new KIO::ApplicationLauncherJob(app);
    job->setUrls({QUrl::fromLocalFile(path)});
    connect(job, &KJob::result, this, [this, job, name = app->name()] {
        if (job->error())
            Q_EMIT told(tr("%1 did not start: %2").arg(name, job->errorString()));
    });
    job->start();
}
