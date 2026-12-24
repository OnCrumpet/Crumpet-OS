#include "device.h"
#include "decide.h"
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
/// Written to whenever something about the versions has changed.
static const auto changes = u"/run/crumpet-os/changed"_s;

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

    if (m_settings.contains(u"old-picture"_s))
        goBack();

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

void Device::setSuggests(bool suggest)
{
    m_settings.setValue(u"suggest"_s, suggest);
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

/// The system says it in English. These are the same sentences (news() in lib/crumpet-os/updater), so
/// that they can be translated. Of a kind that is not known here, the system's stay.
QVariantMap Device::newsInWords(QVariantMap news, const QString &running, const QString &tested) const
{
    const QString kind = news[u"kind"_s].toString(), version = news[u"version"_s].toString();
    const auto say = [&news](const QString &title, const QString &text) {
        news[u"title"_s] = title;
        news[u"text"_s] = text;
    };
    // What was added to a version is another version: 20261220.7.1 is 20261220.7 with something.
    const bool ofTested = !tested.isEmpty() && version.startsWith(tested + u'.');
    if (kind == "held_back"_L1)
        say(tr("What you added holds back an update"),
            m_added.isEmpty() ? tr("Version %1 does not go together with the changes to this system. Until they are taken away, this device gets no fixes.").arg(version)
                              : tr("Version %1 does not go together with %2. Until that is taken away, this device gets no fixes.").arg(version, m_added.join(u", "_s)));
    else if (kind == "failed"_L1)
        say(tr("This device went back to version %1").arg(running),
            (ofTested ? tr("The last change to the system did not work here.") : tr("Version %1 did not work here.").arg(version)) + u' '
                + tr("Your files and settings are as they were, and there is nothing you need to do."));
    else if (kind == "went_back"_L1 && ofTested && running == tested)
        say(tr("This is the tested system again"), tr("Version %1 is running, without what was added to it. Your files are as they were.").arg(running));
    else if (kind == "went_back"_L1)
        say(tr("This device is back on version %1").arg(running),
            tr("Your files are as they were. Fixes that came with version %1 are missing until a newer version comes, or you try it again.").arg(version));
    return news;
}

void Device::readSystem()
{
    ask({u"status"_s}, [this](bool worked, const QByteArray &out, const QString &) {
        const auto status = QJsonDocument::fromJson(out).object();
        if (!worked || status.isEmpty())
            return;
        m_automatic = status[u"automatic"_s].toString();
        m_heldBack = status[u"held_back"_s].toObject()[u"version"_s].toString();
        m_added = status[u"held_back"_s].toObject()[u"packages"_s].toVariant().toStringList();
        m_knowsWhich = !m_added.isEmpty();
        if (!m_knowsWhich)
            m_added = status[u"packages"_s].toVariant().toStringList();
        m_news = newsInWords(status[u"news"_s].toObject().toVariantMap(), status[u"running"_s].toString(), status[u"tested"_s].toString());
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

void Device::seenNews()
{
    const QString id = m_news[u"id"_s].toString();
    m_news.clear();
    Q_EMIT systemChanged();
    if (!id.isEmpty())
        ask({u"seen"_s, id}, [](bool, const QByteArray &, const QString &) {});
}

void Device::setAutomatic(const QString &mode)
{
    ask({u"automatic"_s, mode}, [this](bool worked, const QByteArray &, const QString &why) {
        if (!worked)
            Q_EMIT couldNot(why);
        readSystem();
    });
}

void Device::updateWithout()
{
    if (!m_knowsWhich)
        return;
    m_updateVersion = m_heldBack;
    change(QStringList{u"install"_s, u"without"_s} + m_added);
}

void Device::tryAgain()
{
    ask({u"again"_s}, [this](bool worked, const QByteArray &, const QString &why) {
        if (!worked)
            Q_EMIT couldNot(why);
        readSystem();
    });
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
        setUpdate(code == 0 ? u"restart"_s : u"failed"_s, QString::fromUtf8(process->readAllStandardError()).trimmed());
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

/// A mode as something that is still true after a restart, when its number may be another.
static QString inWords(const KScreen::OutputPtr &screen, const KScreen::ModePtr &mode)
{
    return u"%1 %2x%3 %4"_s.arg(screen->name()).arg(mode->size().width()).arg(mode->size().height()).arg(mode->refreshRate(), 0, 'f', 2);
}

void Device::setMode(const QString &mode)
{
    const auto screen = mainScreen(m_config);
    if (!screen || m_keepPicture || screen->currentModeId() == mode)
        return;
    // A TV that cannot show it goes black, and nobody can choose another then. So it goes
    // back by itself unless someone says that they can see it. KWin remembers the new one at
    // once, so the old one is written down too, for who pulls the plug on a black TV.
    if (const auto old = screen->currentMode()) {
        m_settings.setValue(u"old-picture"_s, inWords(screen, old));
        m_settings.sync();
    }
    m_keepPicture = 15;
    m_keep.start();
    applyMode(mode);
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
        const auto found = std::find_if(modes.begin(), modes.end(), [&](const auto &mode) { return inWords(screen, mode) == old; });
        if ((now && inWords(screen, now) == old) || found == modes.end() || ++m_backTries > 5) {
            m_settings.remove(u"old-picture"_s);
            showPicture();
            return;
        }
        applyMode((*found)->id());
        QTimer::singleShot(2000, this, &Device::goBack); // Did it work?
    });
}
