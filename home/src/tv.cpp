#include "tv.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QGuiApplication>
#include <QScreen>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <cstring>
#include <fcntl.h>
#include <linux/cec.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

struct Tv::Wire {
    int file = -1;
    __u32 can = 0;
    int place = -1; // on the wire, once one was given
    bool found = false;
    bool toShow = false; // it did not hear yet that this device is what to show
    cec::Talk talk;
    QSocketNotifier *said = nullptr, *news = nullptr;
    ~Wire()
    {
        delete said;
        delete news;
        ::close(file);
    }
};

Tv::Tv(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    m_clock.start();
    auto *watch = new QFileSystemWatcher({u"/dev"_s}, this);
    m_soon.setSingleShot(true);
    m_soon.setInterval(700); // It becomes readable a moment after it appears.
    connect(watch, &QFileSystemWatcher::directoryChanged, &m_soon, qOverload<>(&QTimer::start));
    connect(&m_soon, &QTimer::timeout, this, &Tv::look);
    // A stick for this does not know which screen it is plugged in to.
    connect(qGuiApp, &QGuiApplication::primaryScreenChanged, &m_soon, qOverload<>(&QTimer::start));
    m_again.setInterval(2000);
    connect(&m_again, &QTimer::timeout, this, [this] {
        const bool still = m_clock.elapsed() < m_showUntil;
        for (Wire *wire : std::as_const(m_wires))
            if (std::exchange(wire->toShow, wire->toShow && still) && still)
                show(wire);
        if (!still)
            m_again.stop();
    });
    // Also for the power button, which this program does not hear of otherwise.
    auto bus = QDBusConnection::systemBus();
    const auto login = u"org.freedesktop.login1"_s, path = u"/org/freedesktop/login1"_s, manager = u"org.freedesktop.login1.Manager"_s;
    bus.connect(login, path, manager, u"PrepareForSleep"_s, this, SLOT(sleeping(bool)));
    bus.connect(login, path, manager, u"PrepareForShutdownWithMetadata"_s, this, SLOT(turningOff(bool, QVariantMap)));
    holdBack();
    look();
    // Once after the device was turned on. If this program starts again, or the person changes
    // over from Bigscreen, someone may be watching something else on the TV.
    QFile once(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/crumpet-home-tv"_s);
    if (!once.exists() && once.open(QIODevice::WriteOnly) && wakes())
        show();
}

Tv::~Tv()
{
    // Whatever home screen comes next may want its own place on the wire.
    for (Wire *wire : std::as_const(m_wires)) {
        cec_log_addrs none{};
        ioctl(wire->file, CEC_ADAP_S_LOG_ADDRS, &none);
    }
    qDeleteAll(m_wires);
}

void Tv::set(const QString &what, bool on)
{
    m_settings.setValue(what, on);
    Q_EMIT changed();
}

bool Tv::found() const
{
    return std::any_of(m_wires.begin(), m_wires.end(), [](const Wire *wire) { return wire->found; });
}

QString Tv::name() const
{
    for (const Wire *wire : m_wires)
        if (wire->found && !wire->talk.name().isEmpty())
            return wire->talk.name();
    return {};
}

/// USB adapters for this look like a modem until the kernel is told what they are, which only
/// the system may do. Bigscreen talks to them in its own way, so it is not done at every start:
/// session/start ends it.
void Tv::startAdapters()
{
    const auto modems = QDir(u"/sys/class/tty"_s).entryList({u"ttyACM*"_s});
    for (const QString &name : modems) {
        QFile maker(u"/sys/class/tty/"_s + name + u"/device/../idVendor"_s);
        if (!maker.open(QIODevice::ReadOnly) || maker.readAll().trimmed() != "2548") // Pulse-Eight
            continue;
        auto call = QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s, u"StartUnit"_s);
        call << u"crumpet-cec-adapter@%1.service"_s.arg(name) << u"replace"_s;
        QDBusConnection::systemBus().asyncCall(call);
    }
}

void Tv::look()
{
    startAdapters();
    const auto files = QDir(u"/dev"_s).entryList({u"cec*"_s}, QDir::System);
    for (const QString &name : files) {
        const QString path = u"/dev/"_s + name;
        if (m_wires.contains(path))
            continue;
        const int file = ::open(path.toLocal8Bit().constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (file < 0)
            continue;
        cec_caps caps{};
        __u32 mode = CEC_MODE_INITIATOR | CEC_MODE_FOLLOWER;
        if (ioctl(file, CEC_ADAP_G_CAPS, &caps) || !(caps.capabilities & CEC_CAP_LOG_ADDRS) || !(caps.capabilities & CEC_CAP_TRANSMIT)
            || ioctl(file, CEC_S_MODE, &mode)) {
            ::close(file);
            continue;
        }
        auto *wire = new Wire;
        wire->file = file;
        wire->can = caps.capabilities;
        wire->said = new QSocketNotifier(file, QSocketNotifier::Read);
        wire->news = new QSocketNotifier(file, QSocketNotifier::Exception);
        connect(wire->said, &QSocketNotifier::activated, this, [this, path] { read(path); });
        connect(wire->news, &QSocketNotifier::activated, this, [this, path] { news(path); });
        // One that is found late, as an adapter is after a start, still turns the TV on.
        wire->toShow = m_clock.elapsed() < m_showUntil;
        m_wires.insert(path, wire);
        join(wire);
        Q_EMIT changed();
    }
    // The screen may have changed.
    for (Wire *wire : std::as_const(m_wires)) {
        __u16 now = CEC_PHYS_ADDR_INVALID, is = socket();
        if (wire->can & CEC_CAP_PHYS_ADDR && !ioctl(wire->file, CEC_ADAP_G_PHYS_ADDR, &now) && now != is)
            ioctl(wire->file, CEC_ADAP_S_PHYS_ADDR, &is);
    }
}

/// Which socket of the TV the screen in use says it is on.
int Tv::socket() const
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen)
        return cec::nowhere;
    const auto cards = QDir(u"/sys/class/drm"_s).entryList({u"card*-"_s + screen->name()});
    for (const QString &card : cards)
        if (QFile edid(u"/sys/class/drm/"_s + card + u"/edid"_s); edid.open(QIODevice::ReadOnly))
            if (const int socket = cec::socketIn(edid.readAll()); socket != cec::nowhere)
                return socket;
    return cec::nowhere;
}

void Tv::join(Wire *wire)
{
    // A program that stopped may have left its own place behind, and there is only one.
    cec_log_addrs want{};
    ioctl(wire->file, CEC_ADAP_S_LOG_ADDRS, &want);
    want.cec_version = CEC_OP_CEC_VERSION_1_4;
    want.num_log_addrs = 1;
    want.vendor_id = CEC_VENDOR_ID_NONE;
    want.flags = CEC_LOG_ADDRS_FL_ALLOW_RC_PASSTHRU; // The kernel makes keys of the remote's.
    want.primary_device_type[0] = CEC_OP_PRIM_DEVTYPE_PLAYBACK;
    want.log_addr_type[0] = CEC_LOG_ADDR_TYPE_PLAYBACK;
    want.all_device_types[0] = CEC_OP_ALL_DEVTYPE_PLAYBACK;
    std::strncpy(want.osd_name, "Crumpet OS", sizeof want.osd_name - 1);
    if (ioctl(wire->file, CEC_ADAP_S_LOG_ADDRS, &want))
        qWarning("CEC: no place on the wire: %s", std::strerror(errno));
    settle(wire);
}

/// Reads the place that was given, or lost: the kernel asks for it anew when a TV is plugged in.
void Tv::settle(Wire *wire)
{
    cec_log_addrs have{};
    __u16 socket = CEC_PHYS_ADDR_INVALID;
    ioctl(wire->file, CEC_ADAP_G_LOG_ADDRS, &have);
    ioctl(wire->file, CEC_ADAP_G_PHYS_ADDR, &socket);
    const int place = have.log_addr_mask ? have.log_addr[0] : -1;
    wire->talk.setPlace(place < 0 ? cec::nowhere : socket);
    if (place == wire->place)
        return;
    wire->place = place;
    wire->found = false;
    if (place >= 0) {
        if (wire->toShow)
            show(wire);
        say(wire, {{cec::tv, QByteArray(1, CEC_MSG_GIVE_OSD_NAME)}});
    }
    Q_EMIT changed();
}

void Tv::news(const QString &path)
{
    Wire *wire = m_wires.value(path);
    cec_event event;
    while (wire && !ioctl(wire->file, CEC_DQEVENT, &event)) { }
    if (wire && errno == ENODEV) { // Unplugged.
        delete m_wires.take(path);
        Q_EMIT changed();
    } else if (wire) {
        settle(wire);
    }
}

void Tv::read(const QString &path)
{
    Wire *wire = m_wires.value(path);
    cec_msg heard{};
    while (wire && !ioctl(wire->file, CEC_RECEIVE, &heard)) {
        if (cec_msg_recv_is_tx_result(&heard)) {
            // How something that was said arrived. Without a TV nobody says that it did.
            const bool there = heard.tx_status & CEC_TX_STATUS_OK;
            if (there && cec_msg_opcode(&heard) == CEC_MSG_ACTIVE_SOURCE)
                wire->toShow = false;
            if (cec_msg_destination(&heard) == cec::tv && wire->place >= 0 && wire->found != there) {
                wire->found = there;
                Q_EMIT changed();
            }
        } else if (heard.len > 1) {
            const QString name = wire->talk.name();
            const auto what = wire->talk.hear(cec_msg_initiator(&heard), cec_msg_destination(&heard),
                                              QByteArray(reinterpret_cast<const char *>(heard.msg) + 1, heard.len - 1), m_clock.elapsed());
            say(wire, what.answers);
            if (name != wire->talk.name())
                Q_EMIT changed();
            if (what.did == cec::Did::HeldBack)
                Q_EMIT home();
            if (what.did == cec::Did::AskedMenu)
                Q_EMIT menu();
            // Some TVs say it more than once.
            if (what.did == cec::Did::TurnedOff && (m_offSince < 0 || m_clock.elapsed() - m_offSince > 5000 || what.wasShown)) {
                m_offSince = m_clock.elapsed();
                Q_EMIT turnedOff(what.wasShown);
            }
        }
        heard = {};
    }
    if (wire && errno == ENODEV)
        news(path);
}

void Tv::say(Wire *wire, const QList<cec::Message> &all)
{
    for (const auto &one : all) {
        cec_msg message;
        cec_msg_init(&message, wire->place < 0 ? cec::unnamed : wire->place, one.to);
        std::memcpy(message.msg + 1, one.says.constData(), one.says.size());
        message.len = 1 + one.says.size();
        ioctl(wire->file, CEC_TRANSMIT, &message); // It is told later whether it arrived.
    }
}

void Tv::show(Wire *wire)
{
    // A TV that is off, or on its way, may not say where this device is plugged in, or forgets
    // it. So this is said again until it arrives, but not for long: later, someone may have
    // turned it on to watch something else.
    wire->toShow = true;
    say(wire, wire->talk.show());
}

void Tv::show()
{
    m_showUntil = m_clock.elapsed() + 30000;
    m_again.start();
    for (Wire *wire : std::as_const(m_wires))
        show(wire);
}

void Tv::ask()
{
    for (Wire *wire : std::as_const(m_wires))
        if (wire->place >= 0)
            say(wire, {{cec::tv, QByteArray(1, CEC_MSG_GIVE_OSD_NAME)}});
}

/// Asks the system to wait for this program before it sleeps or turns off.
void Tv::holdBack()
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"Inhibit"_s);
    call << u"sleep:shutdown"_s << u"Crumpet Home"_s << tr("The TV is told to turn off") << u"delay"_s;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (const QDBusPendingReply<QDBusUnixFileDescriptor> reply = *watcher; !reply.isError())
            m_wait = reply.value();
        watcher->deleteLater();
    });
}

void Tv::leave()
{
    m_showUntil = -1;
    bool said = false;
    for (Wire *wire : std::as_const(m_wires)) {
        const auto words = rests() ? wire->talk.leave() : QList<cec::Message>();
        say(wire, words);
        said = said || !words.isEmpty();
    }
    // This wire is slow: a few hundredths of a second for every byte.
    QTimer::singleShot(said ? 300 : 0, this, [this] { m_wait = {}; });
}

void Tv::sleeping(bool begins)
{
    if (begins) {
        Q_EMIT slept();
        leave();
        return;
    }
    holdBack();
    if (wakes())
        show();
}

void Tv::turningOff(bool begins, const QVariantMap &how)
{
    if (begins && how.value(u"type"_s).toString() != "reboot"_L1)
        leave();
    else if (begins)
        m_wait = {};
}
