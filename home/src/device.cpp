#include "device.h"
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>
#include <QTimeZone>

using namespace Qt::StringLiterals;

static const auto updater = u"crumpet-os-update"_s;

Device::Device(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    QSettings release(u"/etc/os-release"_s, QSettings::IniFormat);
    m_version = release.value(u"PRETTY_NAME"_s).toString();

    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &Device::tick);
    m_tick.start();
    tick();

    m_keep.setInterval(1000);
    connect(&m_keep, &QTimer::timeout, this, [this] {
        if (--m_keepPicture <= 0)
            undoMode();
        else
            Q_EMIT pictureChanged();
    });

    if (!QStandardPaths::findExecutable(updater).isEmpty()) {
        setUpdate(u"idle"_s);
        ask({u"status"_s}, [this](bool worked, const QByteArray &out, const QString &) {
            const auto status = QJsonDocument::fromJson(out).object();
            if (worked && !status[u"waiting"_s].toString().isEmpty()) {
                m_updateVersion = status[u"waiting"_s].toString();
                setUpdate(u"restart"_s);
            }
        });
    }
}

// --- The time. The system's own zone is in /etc, which cannot be changed yet, so it is kept here
// and handed to the apps by crumpet-home's session.

QString Device::zone() const
{
    const QString saved = m_settings.value(u"zone"_s).toString();
    return QTimeZone::isTimeZoneIdAvailable(saved.toUtf8()) ? saved : QString::fromUtf8(QTimeZone::systemTimeZoneId());
}

void Device::tick()
{
    const QDateTime now = QDateTime::currentDateTimeUtc().toTimeZone(QTimeZone(zone().toUtf8()));
    const QString time = now.toString(halfDays() ? u"h:mm AP"_s : u"HH:mm"_s);
    if (time == m_time)
        return;
    m_time = time;
    m_date = QLocale().toString(now.date(), u"dddd d MMMM"_s);
    Q_EMIT timeChanged();
}

bool Device::halfDays() const
{
    return m_settings.value(u"half-days"_s, QLocale().timeFormat().contains(u"AP"_s, Qt::CaseInsensitive)).toBool();
}

void Device::setHalfDays(bool half)
{
    m_settings.setValue(u"half-days"_s, half);
    m_time.clear();
    tick();
}

QStringList Device::regions() const
{
    return {u"America"_s, u"Europe"_s, u"Asia"_s, u"Africa"_s, u"Australia"_s, u"Pacific"_s, u"Atlantic"_s, u"Indian"_s, u"Antarctica"_s};
}

QVariantList Device::zonesIn(const QString &region) const
{
    QVariantList list;
    const auto all = QTimeZone::availableTimeZoneIds();
    const QDateTime now = QDateTime::currentDateTimeUtc();
    for (const QByteArray &id : all) {
        const QString name = QString::fromUtf8(id);
        if (!name.startsWith(region + u'/'))
            continue;
        const QTimeZone zone(id);
        list << QVariantMap{
            {u"id"_s, name},
            {u"name"_s, name.section(u'/', 1).replace(u'_', u' ').replace(u'/', u", "_s)},
            {u"time"_s, now.toTimeZone(zone).toString(halfDays() ? u"h:mm AP"_s : u"HH:mm"_s)},
        };
    }
    return list;
}

void Device::setZone(const QString &zone)
{
    m_settings.setValue(u"zone"_s, zone);
    m_settings.sync();
    qputenv("TZ", zone.toUtf8());
    // For apps started from now on.
    QProcess::startDetached(u"dbus-update-activation-environment"_s, {u"--systemd"_s, u"TZ"_s});
    m_time.clear();
    tick();
}

void Device::setCalm(bool calm)
{
    m_settings.setValue(u"calm"_s, calm);
    Q_EMIT looksChanged();
}

void Device::setShowTools(bool show)
{
    m_settings.setValue(u"tools"_s, show);
    Q_EMIT looksChanged();
}

void Device::setSize(qreal size)
{
    m_settings.setValue(u"size"_s, size);
    Q_EMIT looksChanged();
}

// --- Power

void Device::power(const QString &method)
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, method);
    call << false; // No password: there may be no keyboard.
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        watcher->deleteLater();
    });
}

void Device::useBigscreen()
{
    if (!QProcess::startDetached(u"crumpet-home-switch"_s, {u"bigscreen"_s}))
        Q_EMIT couldNot(tr("The switch to Plasma Bigscreen is not installed."));
}

// --- Updates: everything goes through crumpet-os-update, as in Crumpet Market.

void Device::ask(const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then)
{
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [process, then](int code) {
        then(code == 0, process->readAllStandardOutput(), QString::fromUtf8(process->readAllStandardError()).trimmed());
        process->deleteLater();
    });
    process->start(updater, arguments);
}

void Device::setUpdate(const QString &state, const QString &says)
{
    m_update = state;
    m_updateSays = says;
    Q_EMIT updateChanged();
}

void Device::checkForUpdate()
{
    setUpdate(u"checking"_s);
    ask({u"check"_s}, [this](bool worked, const QByteArray &out, const QString &why) {
        m_updateVersion = QJsonDocument::fromJson(out).object()[u"available"_s].toString();
        if (!worked)
            setUpdate(u"failed"_s, why);
        else
            setUpdate(m_updateVersion.isEmpty() ? u"idle"_s : u"available"_s, m_updateVersion.isEmpty() ? tr("This is the newest version.") : QString());
    });
}

void Device::installUpdate()
{
    m_updateDone = 0;
    setUpdate(u"installing"_s);
    auto *process = new QProcess(this);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        const auto lines = process->readAllStandardOutput().split('\n');
        for (QByteArray line : lines)
            if (line.endsWith('%')) {
                line.chop(1);
                m_updateDone = line.toInt();
            }
        Q_EMIT updateChanged();
    });
    connect(process, &QProcess::finished, this, [this, process](int code) {
        setUpdate(code == 0 ? u"restart"_s : u"failed"_s, QString::fromUtf8(process->readAllStandardError()).trimmed());
        process->deleteLater();
    });
    process->start(updater, {u"install"_s});
}

// --- The picture

void Device::readPicture()
{
    auto *get = new KScreen::GetConfigOperation;
    connect(get, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        if (done->hasError())
            return;
        m_config = static_cast<KScreen::GetConfigOperation *>(done)->config();
        showPicture();
    });
}

static KScreen::OutputPtr mainScreen(const KScreen::ConfigPtr &config)
{
    KScreen::OutputPtr first;
    if (config)
        for (const auto &output : config->connectedOutputs())
            if (output->isEnabled() && (!first || output->priority() < first->priority()))
                first = output;
    return first;
}

void Device::showPicture()
{
    const auto screen = mainScreen(m_config);
    m_modes.clear();
    m_screen = screen ? (screen->model().isEmpty() ? screen->name() : screen->model()) : QString();
    if (screen) {
        auto modes = screen->modes().values();
        std::sort(modes.begin(), modes.end(), [](const auto &a, const auto &b) {
            const qint64 x = qint64(a->size().width()) * a->size().height(), y = qint64(b->size().width()) * b->size().height();
            return x != y ? x > y : a->refreshRate() > b->refreshRate();
        });
        QStringList seen;
        for (const auto &mode : std::as_const(modes)) {
            // What a TV calls 23.976 and 24 are two rates, and films need the right one.
            const QString rate = QLocale().toString(mode->refreshRate(), 'f', std::abs(mode->refreshRate() - qRound(mode->refreshRate())) < 0.01 ? 0 : 2);
            const QString name = tr("%1 × %2, %3 Hz").arg(mode->size().width()).arg(mode->size().height()).arg(rate);
            if (seen.contains(name))
                continue;
            seen << name;
            m_modes << QVariantMap{{u"id"_s, mode->id()}, {u"name"_s, name}, {u"used"_s, mode->id() == screen->currentModeId()}, {u"best"_s, screen->preferredModeId() == mode->id()}};
        }
    }
    Q_EMIT pictureChanged();
}

void Device::applyMode(const QString &mode)
{
    const auto screen = mainScreen(m_config);
    if (!screen)
        return;
    screen->setCurrentModeId(mode);
    auto *set = new KScreen::SetConfigOperation(m_config);
    connect(set, &KScreen::SetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        if (done->hasError())
            Q_EMIT couldNot(done->errorString());
        readPicture();
    });
}

void Device::setMode(const QString &mode)
{
    const auto screen = mainScreen(m_config);
    if (!screen || m_keepPicture || screen->currentModeId() == mode)
        return;
    m_oldMode = screen->currentModeId();
    // A TV that cannot show it goes black, and nobody can choose another then. So it goes
    // back by itself unless someone says that they can see it.
    m_keepPicture = 15;
    m_keep.start();
    applyMode(mode);
}

void Device::keepMode()
{
    m_keep.stop();
    m_keepPicture = 0;
    Q_EMIT pictureChanged();
}

void Device::undoMode()
{
    keepMode();
    applyMode(m_oldMode);
}
