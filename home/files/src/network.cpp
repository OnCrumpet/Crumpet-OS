#include "network.h"
#include "names.h"
#include <KIO/Global>
#include <KIO/Job>
#include <QFile>
#include <QHostInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

using namespace Qt::StringLiterals;

static QString settingsFile() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-files.conf"_s; }

/// systemd locks it with a key of this device that only the system can read, and of its security chip
/// if it has one: a copy of the file alone is of no use to anyone.
static QByteArray creds(const QString &what, const QByteArray &in)
{
    QProcess process;
    process.setStandardErrorFile(QProcess::nullDevice());
    process.start(u"systemd-creds"_s, {u"--user"_s, u"--name=crumpet-files"_s, what, u"-"_s, u"-"_s});
    process.write(in);
    process.closeWriteChannel();
    if (!process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        process.kill();
        process.waitForFinished(1000);
        return {};
    }
    return process.readAllStandardOutput();
}

Network::Network(QObject *parent) : QObject(parent), m_settings(settingsFile(), QSettings::IniFormat)
{
    unseal();
}

QString Network::hostOf(const QString &address) { return QUrl(address).host().toLower(); }

void Network::unseal()
{
    const auto sealed = m_settings.value("network/sealed").toByteArray();
    if (sealed.isEmpty())
        return;
    const auto all = QJsonDocument::fromJson(creds(u"decrypt"_s, sealed)).object();
    for (auto it = all.begin(); it != all.end(); ++it)
        m_who[it.key()] = {it.value()[u"user"].toString(), it.value()[u"password"].toString()};
}

QVariantList Network::folders() const
{
    QVariantList list;
    const auto all = m_settings.value("network/folders").toStringList();
    for (const QString &address : all)
        list << QVariantMap{{u"path"_s, address}, {u"name"_s, names::of(address)}, {u"about"_s, names::of(u"smb://"_s + QUrl(address).host())}};
    return list;
}

// KDE marks a computer that it found by itself (WS-Discovery) with an ending on its name. Listing and
// copying understand it. Making a folder, renaming, deleting and reading for kio-fuse do not.
constexpr auto foundByItself = ".kio-discovery-wsd"_L1;

void Network::reach(const QString &address, QObject *who, std::function<void()> done)
{
    const QString host = hostOf(address);
    if (!host.endsWith(foundByItself) || m_places.contains(host)) {
        done();
        return;
    }
    // In the order in which KDE tries them.
    const QString name = host.chopped(foundByItself.size()), local = name + ".local"_L1;
    QHostInfo::lookupHost(local, who, [this, host, name, local, done](const QHostInfo &info) {
        m_places[host] = info.error() == QHostInfo::NoError && !info.addresses().isEmpty() ? local : name;
        done();
    });
}

QUrl Network::full(const QString &address) const
{
    QUrl url(address);
    if (url.host().endsWith(foundByItself))
        url.setHost(m_places.value(hostOf(address), url.host().chopped(foundByItself.size())));
    if (const auto who = m_who.constFind(hostOf(address)); who != m_who.constEnd() && !who->user.isEmpty()) {
        url.setUserName(who->user, QUrl::DecodedMode);
        url.setPassword(who->password, QUrl::DecodedMode);
    }
    return url;
}

QString Network::addressOf(const QString &typed) const
{
    QString text = typed.trimmed();
    text.replace(u'\\', u'/');
    if (const auto start = text.indexOf("://"_L1); start >= 0) {
        if (text.first(start).compare("smb"_L1, Qt::CaseInsensitive) != 0)
            return {};
        text = text.sliced(start + 3);
    }
    while (text.startsWith(u'/'))
        text.remove(0, 1);
    while (text.endsWith(u'/'))
        text.chop(1);
    QUrl url;
    url.setScheme(u"smb"_s);
    url.setHost(text.section(u'/', 0, 0));
    url.setPath(u'/' + text.section(u'/', 1), QUrl::DecodedMode);
    // A name and password in it are not taken: they would be shown.
    return url.isValid() && !url.host().isEmpty() && !text.contains(u'@') ? url.toString(QUrl::FullyEncoded) : QString();
}

void Network::signIn(const QString &address, const QString &user, const QString &password, bool keep)
{
    m_who[hostOf(address)] = {user, password};
    if (!keep)
        return;
    QStringList kept = m_settings.value("network/kept").toStringList();
    if (!kept.contains(hostOf(address)))
        kept << hostOf(address);
    QJsonObject all;
    for (const QString &host : std::as_const(kept))
        if (const auto who = m_who.constFind(host); who != m_who.constEnd())
            all[host] = QJsonObject{{u"user"_s, who->user}, {u"password"_s, who->password}};
    const QByteArray sealed = creds(u"encrypt"_s, QJsonDocument(all).toJson(QJsonDocument::Compact));
    if (sealed.isEmpty()) {
        Q_EMIT cannotKeep();
        return;
    }
    m_settings.setValue("network/kept", kept);
    m_settings.setValue("network/sealed", sealed);
    m_settings.sync();
}

QString Network::userFor(const QString &address) const { return m_who.value(hostOf(address)).user; }

void Network::remember(const QString &address)
{
    // The folder that is shared, and not one in it or the whole computer.
    const QUrl url(address);
    if (url.host().isEmpty() || url.path().section(u'/', 1, 1).isEmpty())
        return;
    QUrl top = url;
    top.setPath(u'/' + url.path().section(u'/', 1, 1));
    const QString share = top.toString(QUrl::FullyEncoded);
    QStringList all = m_settings.value("network/folders").toStringList();
    if (all.contains(share))
        return;
    m_settings.setValue("network/folders", all << share);
    Q_EMIT changed();
}

void Network::forget(const QString &address)
{
    QStringList all = m_settings.value("network/folders").toStringList();
    all.removeAll(address);
    m_settings.setValue("network/folders", all);
    const QString host = hostOf(address);
    if (std::none_of(all.cbegin(), all.cend(), [&](const QString &other) { return hostOf(other) == host; })) {
        m_who.remove(host);
        QStringList kept = m_settings.value("network/kept").toStringList();
        if (kept.removeAll(host)) {
            QJsonObject left;
            for (const QString &one : std::as_const(kept))
                if (const auto who = m_who.constFind(one); who != m_who.constEnd())
                    left[one] = QJsonObject{{u"user"_s, who->user}, {u"password"_s, who->password}};
            const QByteArray sealed = left.isEmpty() ? QByteArray() : creds(u"encrypt"_s, QJsonDocument(left).toJson(QJsonDocument::Compact));
            m_settings.setValue("network/kept", sealed.isEmpty() ? QStringList() : kept);
            m_settings.setValue("network/sealed", sealed);
        }
    }
    m_settings.sync();
    Q_EMIT changed();
}

bool Network::wantsPassword(const KJob *job)
{
    // The last is KIO's own window for passwords, which is not there on every home screen.
    return job->error() == KIO::ERR_ACCESS_DENIED || job->error() == KIO::ERR_PASSWD_SERVER || job->error() == KIO::ERR_CANNOT_LOGIN || job->error() == KIO::ERR_CANNOT_AUTHENTICATE;
}

QString Network::trouble(const KJob *job, const QString &address)
{
    switch (job->error()) {
    case KIO::ERR_CANNOT_CONNECT:
    case KIO::ERR_UNKNOWN_HOST:
    case KIO::ERR_SERVER_TIMEOUT:
    case KIO::ERR_CONNECTION_BROKEN:
    case KIO::ERR_WORKER_DEFINED: // What KDE's part for shared folders says when nobody is there.
        return tr("%1 does not answer. Is it switched on, and on the same network?").arg(names::of(u"smb://"_s + QUrl(address).host()));
    case KIO::ERR_DOES_NOT_EXIST:
        return tr("It is not there any more.");
    case KIO::ERR_DISK_FULL:
        return tr("There is not enough room for it.");
    case KIO::ERR_ACCESS_DENIED:
    case KIO::ERR_WRITE_ACCESS_DENIED:
    case KIO::ERR_CANNOT_LOGIN:
    case KIO::ERR_CANNOT_AUTHENTICATE:
    case KIO::ERR_PASSWD_SERVER:
        return tr("It is not allowed there.");
    default:
        return job->errorString().section(u'\n', 0, 0);
    }
}

void Network::quietly(KIO::Job *job)
{
    job->addMetaData(u"no-auth-prompt"_s, u"true"_s);
    job->setUiDelegate(nullptr);
}
