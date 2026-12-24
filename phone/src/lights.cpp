#include "lights.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFile>

using namespace Qt::StringLiterals;

static uint number(const QString &file)
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toUInt() : 0;
}

Lights::Lights(const QString &folder, QObject *parent)
    : QObject(parent)
{
    const auto in = [&](const QString &kind) { return QDir(folder + u'/' + kind).entryList(QDir::AllEntries | QDir::NoDotAndDotDot); };
    for (const QString &name : in(u"backlight"_s)) {
        const uint most = number(folder + u"/backlight/"_s + name + u"/max_brightness"_s);
        if (most) {
            m_screenName = name;
            m_screenMost = most;
            m_screen = qRound(100.0 * number(folder + u"/backlight/"_s + name + u"/brightness"_s) / most);
            break;
        }
    }
    // Every phone calls it a little differently: "white:flash", "white:torch", "led:flash_0".
    for (const QString &name : in(u"leds"_s))
        if (name.contains("torch"_L1) || name.contains("flash"_L1)) {
            m_torchName = name;
            m_torchMost = number(folder + u"/leds/"_s + name + u"/max_brightness"_s);
            m_torch = number(folder + u"/leds/"_s + name + u"/brightness"_s) > 0;
            break;
        }
    // A finger on the slider says a hundred numbers a second. The last one counts.
    m_soon.setSingleShot(true);
    m_soon.setInterval(30);
    connect(&m_soon, &QTimer::timeout, this, [this] { write(u"backlight"_s, m_screenName, std::max(1u, uint(m_screenMost * m_screen / 100.0))); });
}

void Lights::setScreen(int percent)
{
    percent = qBound(1, percent, 100);
    if (!hasScreen() || percent == m_screen)
        return;
    m_screen = percent;
    if (!m_soon.isActive())
        m_soon.start();
    Q_EMIT changed();
}

void Lights::setTorch(bool on)
{
    if (!hasTorch() || on == m_torch)
        return;
    m_torch = on;
    write(u"leds"_s, m_torchName, on ? m_torchMost : 0);
    Q_EMIT changed();
}

void Lights::write(const QString &kind, const QString &name, uint value)
{
    auto ask = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1/session/auto"_s, u"org.freedesktop.login1.Session"_s, u"SetBrightness"_s);
    ask << kind << name << value;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        if (watcher->isError())
            Q_EMIT couldNot(watcher->error().message());
        watcher->deleteLater();
    });
}
