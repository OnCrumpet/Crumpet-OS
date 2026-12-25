#include "share.h"
#include "../../files/src/names.h"
#include "../../files/src/network.h"
#include <KIO/ListJob>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

void Share::open(std::function<void(const QString &, const QString &)> done)
{
    m_waiting << std::move(done);
    if (m_waiting.size() > 1)
        return;
    // Asked each time: Files takes it away for everybody when it closes, if nothing in it is in use.
    m_network->reach(m_address, this, [this] { ask(); });
}

void Share::ask()
{
    // kio-fuse does not say why something cannot be opened. This does, and never opens a window that
    // asks for a password, which a remote could not answer.
    auto *job = KIO::listDir(m_network->full(m_address), KIO::HideProgressInfo);
    Network::quietly(job);
    connect(job, &KJob::result, this, [this](KJob *job) {
        m_wantsPassword = Network::wantsPassword(job);
        if (job->error()) {
            m_network->lost(m_address);
            answer({}, Network::trouble(job, m_address));
        } else {
            mount();
        }
    });
}

void Share::mount()
{
    if (m_retired) { // Nobody wants it any more, so it is not opened for others either.
        answer({}, tr("It is not there any more."));
        return;
    }
    m_mounts = true;
    auto call = QDBusMessage::createMethodCall(u"org.kde.KIOFuse"_s, u"/org/kde/KIOFuse"_s, u"org.kde.KIOFuse.VFS"_s, u"mountUrl"_s);
    call << m_network->full(m_address).toString(QUrl::FullyEncoded);
    auto *wait = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call, 30000), this);
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, wait] {
        wait->deleteLater();
        m_mounts = false;
        const QDBusPendingReply<QString> reply = *wait;
        const QString path = reply.isError() ? QString() : QDir::cleanPath(reply.value());
        if (!path.isEmpty())
            Q_EMIT mounted(path);
        answer(path, path.isEmpty() ? names::tr("%1 does not answer. Is it switched on, and on the same network?").arg(names::of(u"smb://"_s + QUrl(m_address).host())) : QString());
    });
}

void Share::answer(const QString &base, const QString &trouble)
{
    const auto waiting = std::exchange(m_waiting, {});
    for (const auto &one : waiting)
        one(base, trouble);
    if (m_retired)
        deleteLater();
}

void Share::retire()
{
    m_retired = true;
    if (m_waiting.isEmpty())
        deleteLater();
}
