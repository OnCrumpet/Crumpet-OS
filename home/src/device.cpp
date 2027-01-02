#include "device.h"
#include "behind.h"
#include "decide.h"
#include "news.h"
#include <KScreen/GetConfigOperation>
#include <KScreen/Mode>
#include <KScreen/Output>
#include <KScreen/SetConfigOperation>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QTimeZone>

using namespace Qt::StringLiterals;

static const auto updater = u"crumpet-os-update"_s, switcher = u"crumpet-os-switch"_s;
/// Written to whenever something about the versions has changed.
static const auto changes = u"/run/crumpet-os/changed"_s;

static QString inWords(const QString &why);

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

    // Crumpet Photos puts it there while this runs.
    QDir().mkpath(behind::folder());
    auto *watch = new QFileSystemWatcher({behind::folder()}, this);
    connect(watch, &QFileSystemWatcher::directoryChanged, this, &Device::lookBehind);
    lookBehind();

    if (m_settings.contains(u"old-picture"_s))
        goBack();

    lookForOthers();
    if (!QStandardPaths::findExecutable(updater).isEmpty()) {
        setUpdate(u"idle"_s);
        // An update may come by itself, and Crumpet Market changes things too.
        m_soon.setSingleShot(true);
        connect(&m_soon, &QTimer::timeout, this, &Device::readSystem);
        m_watcher.addPath(changes);
        connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_soon.start(1500); });
        readSystem();
    }
}

// --- The time. The zone belongs to the whole device: systemd keeps it (docs/SETTINGS.md).

QString Device::zone() const
{
    return QString::fromUtf8(QTimeZone::systemTimeZoneId());
}

/// As the country writes it, unless the person wants the other clock.
QString Device::clock(const QDateTime &when) const
{
    const QString usual = QLocale().timeFormat(QLocale::ShortFormat);
    const bool same = usual.contains(u"AP"_s, Qt::CaseInsensitive) == halfDays();
    return QLocale().toString(when.time(), same ? usual : halfDays() ? u"h:mm AP"_s : u"HH:mm"_s);
}

void Device::tick()
{
    const QDateTime now = QDateTime::currentDateTimeUtc().toTimeZone(QTimeZone(zone().toUtf8()));
    const QString time = clock(now);
    if (time == m_time)
        return;
    m_time = time;
    m_date = QLocale().toString(now.date(), decide::withoutYear(QLocale().dateFormat(QLocale::LongFormat)));
    Q_EMIT timeChanged();
}

void Device::speakAgain()
{
    m_time.clear();
    tick();
    if (m_config)
        showPicture();
    if (m_update != u"none"_s)
        readSystem();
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
            {u"time"_s, clock(now.toTimeZone(zone))},
        };
    }
    return list;
}

void Device::setZone(const QString &zone)
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.timedate1"_s, u"/org/freedesktop/timedate1"_s, u"org.freedesktop.timedate1"_s, u"SetTimezone"_s);
    call << zone << false;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        watcher->deleteLater();
        m_time.clear();
        tick();
    });
}

void Device::setCalm(bool calm)
{
    m_settings.setValue(u"calm"_s, calm);
    Q_EMIT looksChanged();
}

void Device::setContrast(bool contrast)
{
    m_settings.setValue(u"contrast"_s, contrast);
    Q_EMIT looksChanged();
}

void Device::setShowTools(bool show)
{
    m_settings.setValue(u"tools"_s, show);
    Q_EMIT looksChanged();
}

void Device::refuse(const QString &id)
{
    if (id.isEmpty() || refused().contains(id))
        return;
    m_settings.setValue(u"refused"_s, refused() << id);
    Q_EMIT looksChanged();
}

void Device::like(const QString &id, bool on)
{
    QStringList all = liked();
    all.removeAll(id);
    if (on)
        all << id;
    m_settings.setValue(u"liked"_s, all);
    Q_EMIT looksChanged();
}

void Device::setSuggests(bool suggest)
{
    m_settings.setValue(u"suggest"_s, suggest);
    if (suggest)
        m_settings.remove(u"refused"_s);
    Q_EMIT looksChanged();
}

void Device::setClicks(bool click)
{
    m_settings.setValue(u"clicks"_s, click);
    Q_EMIT looksChanged();
}

void Device::clearBehind()
{
    QFile::remove(behind::file());
    lookBehind();
}

void Device::lookBehind()
{
    const QFileInfo file(behind::file());
    const QString now = file.isFile() ? QString::number(file.lastModified().toMSecsSinceEpoch()) : QString();
    if (now == m_behind)
        return;
    m_behind = now;
    Q_EMIT behindChanged();
}

void Device::setColour(const QString &colour)
{
    m_settings.setValue(u"colour"_s, colour);
    Q_EMIT looksChanged();
}

void Device::setMessages(const QString &when)
{
    m_settings.setValue(u"messages"_s, when);
    Q_EMIT looksChanged();
}

void Device::setSize(qreal size)
{
    m_settings.setValue(u"size"_s, size);
    Q_EMIT looksChanged();
}

// --- Power

void Device::power(const QString &method, bool unasked)
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, method);
    call << false; // No password: there may be no keyboard.
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, unasked] {
        if (watcher->isError() && unasked)
            Q_EMIT staysOn();
        else if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        watcher->deleteLater();
    });
}

void Device::lookForOthers()
{
    if (QStandardPaths::findExecutable(switcher).isEmpty())
        return;
    askProgram(switcher, {u"list"_s}, [this](bool worked, const QByteArray &out, const QString &) {
        const auto others = QJsonDocument::fromJson(out).array().toVariantList();
        if (!worked || others == m_others)
            return;
        m_others = others;
        Q_EMIT othersChanged();
    });
}

void Device::restartInto(const QString &id)
{
    // A second restart is refused while the first one waits for a program, and that would take back the choice.
    if (m_leaving)
        return;
    m_leaving = true;
    // Not for good: the restart may never come, or the command not even start.
    QTimer::singleShot(60'000, this, [this] { m_leaving = false; });
    askProgram(switcher, {u"to"_s, id}, [this](bool worked, const QByteArray &, const QString &why) {
        m_leaving = worked;
        if (!worked)
            Q_EMIT couldNot(inWords(why));
    });
}

void Device::endTheDay()
{
    const auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"CanSuspend"_s);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        const QDBusPendingReply<QString> reply = *watcher;
        // "na" is a device that cannot, and the others would ask somebody.
        power(!reply.isError() && reply.value() == "yes"_L1 ? u"Suspend"_s : u"PowerOff"_s, true);
        watcher->deleteLater();
    });
}

void Device::useBigscreen()
{
    if (!QProcess::startDetached(u"crumpet-home-switch"_s, {u"bigscreen"_s}))
        Q_EMIT couldNot(tr("The switch to Plasma Bigscreen is not installed."));
}

// --- Updates: everything goes through crumpet-os-update, as in Crumpet Market.

/// The commands say in English what is wrong. What can be expected gets the person's language.
static QString inWords(const QString &why)
{
    const struct { QLatin1StringView starts; QString says; } known[] = {
        {"Nothing was changed: this needs the PIN"_L1, Device::tr("Nothing was changed, because it needs the PIN.")},
        {"Nothing was erased: this needs the PIN"_L1, Device::tr("Nothing was erased, because it needs the PIN.")},
        {"The system is already being changed"_L1, Device::tr("The system is being changed")},
        {"This can only be done by someone at the device"_L1, Device::tr("This can only be done by someone at the device.")},
        {"This system is not there any more"_L1, Device::tr("This system is not there any more.")},
        {"This device does not let another system be chosen"_L1, Device::tr("This device does not let another system be chosen from here. Its own start menu can: the key is often F12, F11, F8 or Esc, right after switching on.")},
        {"This version was just installed and is still being checked"_L1, Device::tr("This version is new here and still being checked. Try again in a few minutes.")},
    };
    for (const auto &one : known)
        if (why.startsWith(one.starts))
            return one.says;
    return why;
}

void Device::ask(const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then)
{
    askProgram(updater, arguments, then);
}

void Device::askProgram(const QString &program, const QStringList &arguments, const std::function<void(bool, const QByteArray &, const QString &)> &then)
{
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [process, then](int code) {
        then(code == 0, process->readAllStandardOutput(), QString::fromUtf8(process->readAllStandardError()).trimmed());
        process->deleteLater();
    });
    process->start(program, arguments);
}

void Device::setUpdate(const QString &state, const QString &says)
{
    m_update = state;
    m_updateSays = says;
    Q_EMIT updateChanged();
}

void Device::readSystem()
{
    ask({u"status"_s}, [this](bool worked, const QByteArray &out, const QString &) {
        const auto status = QJsonDocument::fromJson(out).object();
        if (!worked || status.isEmpty())
            return;
        m_automatic = status[u"automatic"_s].toString();
        m_previous = status[u"waiting"_s].toString().isEmpty() ? status[u"previous"_s].toString() : QString();
        m_trial = status[u"trial"_s].toBool();
        m_heldBack = status[u"held_back"_s].toObject()[u"version"_s].toString();
        m_added = status[u"held_back"_s].toObject()[u"packages"_s].toVariant().toStringList();
        m_knowsWhich = !m_added.isEmpty();
        if (!m_knowsWhich)
            m_added = status[u"packages"_s].toVariant().toStringList();
        m_news = news::inWords(status[u"news"_s].toObject().toVariantMap(), status[u"running"_s].toString(), status[u"tested"_s].toString(), m_added);
        const auto looked = status[u"looked"_s].toInteger();
        const auto when = QDateTime::fromSecsSinceEpoch(looked, QTimeZone(zone().toUtf8()));
        m_looked = looked ? tr("Last looked on %1, %2").arg(QLocale().toString(when.date(), decide::withoutYear(QLocale().dateFormat(QLocale::LongFormat))), clock(when)) : QString();
        Q_EMIT systemChanged();

        // What was asked for here says itself how it goes.
        if (m_update == u"checking"_s || m_update == u"installing"_s)
            return;
        const QString waiting = status[u"waiting"_s].toString();
        QString newest = status[u"newest_seen"_s].toString();
        if (newest == m_heldBack)
            newest.clear(); // Installing it would fail again. The page says why.
        const bool busy = status[u"busy"_s].toBool();
        if (busy)
            m_soon.start(10000);
        const QString state = busy ? u"busy"_s : !waiting.isEmpty() ? u"restart"_s : !newest.isEmpty() ? u"available"_s : u"idle"_s;
        // Why something failed stays until there is something newer to say.
        if (m_update == u"failed"_s && (state == u"idle"_s || state == u"available"_s))
            return;
        m_updateVersion = waiting.isEmpty() ? newest : waiting;
        if (state != m_update)
            setUpdate(state);
        else
            Q_EMIT updateChanged();
    });
}

void Device::seenNews(const QString &id)
{
    if (id.isEmpty())
        return;
    if (m_news[u"id"_s] == id) {
        m_news.clear();
        Q_EMIT systemChanged();
    }
    // There may be something else to say, which waited until this was read.
    ask({u"seen"_s, id}, [this](bool worked, const QByteArray &, const QString &) {
        if (worked)
            readSystem();
    });
}

void Device::setAutomatic(const QString &mode)
{
    ask({u"automatic"_s, mode}, [this](bool worked, const QByteArray &, const QString &why) {
        if (!worked)
            Q_EMIT couldNot(inWords(why));
        readSystem();
    });
}

void Device::updateWithout(const QStringList &packages)
{
    if (packages.isEmpty())
        return;
    m_updateVersion = m_heldBack;
    change(QStringList{u"install"_s, u"without"_s} + packages);
}

void Device::goBackAVersion()
{
    ask({u"rollback"_s}, [this](bool worked, const QByteArray &, const QString &why) {
        if (worked)
            Q_EMIT wentBack();
        else
            Q_EMIT couldNot(inWords(why));
        readSystem();
    });
}

void Device::eraseEverything()
{
    if (m_erasing)
        return;
    m_erasing = true;
    Q_EMIT systemChanged();
    auto *process = new QProcess(this);
    const auto over = [this, process](const QString &why) {
        m_erasing = false;
        Q_EMIT systemChanged();
        Q_EMIT couldNot(inWords(why));
        process->deleteLater();
    };
    // When this worked, the device is about to restart. If it is still here long after, it did not.
    connect(process, &QProcess::finished, this, [this, process, over](int code) {
        if (code)
            over(QString::fromUtf8(process->readAllStandardError()).trimmed());
        else
            QTimer::singleShot(120000, this, [over] { over(tr("The device did not restart, so perhaps nothing was erased. Restart it and try again.")); });
    });
    connect(process, &QProcess::errorOccurred, this, [process, over](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) over(process->errorString()); });
    process->start(u"crumpet-os-reset"_s, {u"--erase-everything"_s});
}

void Device::tryAgain()
{
    ask({u"again"_s}, [this](bool worked, const QByteArray &, const QString &why) {
        if (!worked)
            Q_EMIT couldNot(inWords(why));
        readSystem();
    });
}

void Device::checkForUpdate()
{
    setUpdate(u"checking"_s);
    ask({u"check"_s}, [this](bool worked, const QByteArray &out, const QString &why) {
        m_updateVersion = QJsonDocument::fromJson(out).object()[u"available"_s].toString();
        if (!worked)
            setUpdate(u"failed"_s, inWords(why));
        else
            setUpdate(m_updateVersion.isEmpty() ? u"idle"_s : u"available"_s, m_updateVersion.isEmpty() ? tr("This is the newest version.") : QString());
    });
}

void Device::change(const QStringList &what)
{
    m_updateDone = 0;
    if (what.first() != u"install"_s)
        m_updateVersion.clear();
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
        setUpdate(code == 0 ? u"restart"_s : u"failed"_s, inWords(QString::fromUtf8(process->readAllStandardError()).trimmed()));
        process->deleteLater();
        readSystem();
    });
    process->start(updater, what);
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
    const auto can = screen ? screen->capabilities() : KScreen::Output::Capabilities();
    m_hdr = !(can & KScreen::Output::Capability::HighDynamicRange) ? u"no"_s : screen->isHdrEnabled() ? u"on"_s : u"off"_s;
    m_vrr = !(can & KScreen::Output::Capability::Vrr) ? u"no"_s : screen->vrrPolicy() != KScreen::Output::VrrPolicy::Never ? u"on"_s : u"off"_s;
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

void Device::applyMode(const QString &mode, bool hdr)
{
    const auto screen = mainScreen(m_config);
    if (!screen)
        return;
    screen->setCurrentModeId(mode);
    if (screen->isHdrEnabled() != hdr) {
        // Together, as in Plasma's settings: HDR's colours are the wide ones.
        screen->setHdrEnabled(hdr);
        if (screen->capabilities() & KScreen::Output::Capability::WideColorGamut)
            screen->setWcgEnabled(hdr);
    }
    apply();
}

void Device::setVrr(bool on)
{
    const auto screen = mainScreen(m_config);
    if (!screen || m_keepPicture)
        return;
    // Only for what fills the screen. Elsewhere some TVs flicker with it.
    screen->setVrrPolicy(on ? KScreen::Output::VrrPolicy::Automatic : KScreen::Output::VrrPolicy::Never);
    apply();
}

void Device::apply()
{
    auto *set = new KScreen::SetConfigOperation(m_config);
    connect(set, &KScreen::SetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        if (done->hasError())
            Q_EMIT couldNot(done->errorString());
        readPicture();
    });
}

/// A picture as something that is still true after a restart, when the mode's number may be another.
static QString inWords(const KScreen::OutputPtr &screen, const KScreen::ModePtr &mode, bool hdr)
{
    return u"%1 %2x%3 %4%5"_s.arg(screen->name()).arg(mode->size().width()).arg(mode->size().height()).arg(mode->refreshRate(), 0, 'f', 2).arg(hdr ? u" hdr"_s : QString());
}

void Device::setMode(const QString &mode)
{
    if (const auto screen = mainScreen(m_config))
        tryPicture(mode, screen->isHdrEnabled());
}

void Device::setHdr(bool on)
{
    if (const auto screen = mainScreen(m_config))
        tryPicture(screen->currentModeId(), on);
}

void Device::tryPicture(const QString &mode, bool hdr)
{
    const auto screen = mainScreen(m_config);
    if (!screen || m_keepPicture || (screen->currentModeId() == mode && screen->isHdrEnabled() == hdr))
        return;
    // A TV that cannot show it goes black, and nobody can choose another then. So it goes
    // back by itself unless someone says that they can see it. KWin remembers the new one at
    // once, so the old one is written down too, for who pulls the plug on a black TV.
    if (const auto old = screen->currentMode()) {
        m_settings.setValue(u"old-picture"_s, inWords(screen, old, screen->isHdrEnabled()));
        m_settings.sync();
    }
    m_keepPicture = 15;
    m_keep.start();
    applyMode(mode, hdr);
}

void Device::keepMode()
{
    m_keep.stop();
    m_keepPicture = 0;
    m_settings.remove(u"old-picture"_s);
    Q_EMIT pictureChanged();
}

void Device::undoMode()
{
    m_keep.stop();
    m_keepPicture = 0;
    m_backTries = 0;
    Q_EMIT pictureChanged();
    goBack();
}

/// To the picture before the one that nobody confirmed. A TV may leave the cable while it is
/// black, so this goes on until there is a screen to set.
void Device::goBack()
{
    auto *get = new KScreen::GetConfigOperation;
    connect(get, &KScreen::GetConfigOperation::finished, this, [this](KScreen::ConfigOperation *done) {
        const QString old = m_settings.value(u"old-picture"_s).toString();
        if (old.isEmpty() || m_keepPicture)
            return;
        if (!done->hasError())
            m_config = static_cast<KScreen::GetConfigOperation *>(done)->config();
        const auto screen = mainScreen(m_config);
        if (done->hasError() || !screen || !old.startsWith(screen->name() + u' ')) {
            QTimer::singleShot(3000, this, &Device::goBack);
            return;
        }
        const auto now = screen->currentMode();
        const auto modes = screen->modes();
        const bool hdr = old.endsWith(" hdr"_L1);
        const auto found = std::find_if(modes.begin(), modes.end(), [&](const auto &mode) { return inWords(screen, mode, hdr) == old; });
        if ((now && inWords(screen, now, screen->isHdrEnabled()) == old) || found == modes.end() || ++m_backTries > 5) {
            m_settings.remove(u"old-picture"_s);
            showPicture();
            return;
        }
        applyMode((*found)->id(), hdr);
        QTimer::singleShot(2000, this, &Device::goBack); // Did it work?
    });
}
