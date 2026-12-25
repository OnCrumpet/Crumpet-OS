#include "sharper.h"
#include "decide.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

Sharper::Sharper(QObject *parent)
    : QObject(parent)
{
    look();
}

void Sharper::read()
{
    // Plasma Bigscreen has the same switch, in a program of its own.
    const auto config = KSharedConfig::openConfig(u"kwinrc"_s);
    config->reparseConfiguration();
    const bool on = !m_offForNow && config->group(u"Plugins"_s).readEntry("crumpet_upscalerEnabled", false);
    const bool compares = config->group(u"Effect-crumpet_upscaler"_s).readEntry("SideBySide", false);
    if (on == m_on && compares == m_compares)
        return;
    m_on = on;
    m_compares = compares;
    Q_EMIT changed();
}

bool Sharper::write(const QString &group, const QString &key, bool value)
{
    const auto config = KSharedConfig::openConfig(u"kwinrc"_s);
    config->group(group).writeEntry(key, value);
    config->syncNow();
    config->reparseConfiguration();
    const bool kept = config->group(group).readEntry(key, false) == value;
    read();
    return kept;
}

void Sharper::ask(const QDBusMessage &what, const std::function<void(const QDBusMessage &)> &then)
{
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(what), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, then] {
        then(watcher->reply());
        watcher->deleteLater();
    });
}

void Sharper::tell(const QString &what, const std::function<void(const QDBusMessage &)> &then)
{
    auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, what);
    call << u"crumpet_upscaler"_s;
    ask(call, then);
}

/// What KWin answers to a yes-or-no question. No answer is a no.
static bool yes(const QDBusMessage &reply)
{
    return reply.type() == QDBusMessage::ReplyMessage && reply.arguments().value(0).toBool();
}

void Sharper::setOn(bool on)
{
    m_offForNow = false;
    const bool kept = write(u"Plugins"_s, u"crumpet_upscalerEnabled"_s, on);
    // Switching off works at least until the next start, also when that cannot be written down.
    m_offForNow = !on && !kept;
    read();
    if (!kept)
        Q_EMIT couldNotKeep();
    setDid({});
    if (!on) {
        tell(u"unloadEffect"_s, [](const QDBusMessage &) {});
        return;
    }
    if (!kept)
        return;
    // KWin also says no when it runs already, so what counts is whether it runs then.
    tell(u"loadEffect"_s, [](const QDBusMessage &) {});
    tell(u"isEffectLoaded"_s, [this](const QDBusMessage &reply) {
        // Pressed again in the meantime: then this answer is no longer about what is wanted.
        if (!m_on)
            return;
        if (yes(reply)) {
            look();
            return;
        }
        write(u"Plugins"_s, u"crumpet_upscalerEnabled"_s, false);
        Q_EMIT couldNot();
    });
}

void Sharper::setCompares(bool compare)
{
    if (!write(u"Effect-crumpet_upscaler"_s, u"SideBySide"_s, compare)) {
        Q_EMIT couldNotKeep();
        return;
    }
    tell(u"reconfigureEffect"_s, [](const QDBusMessage &) {});
}

void Sharper::look()
{
    read();
    tell(u"isEffectSupported"_s, [this](const QDBusMessage &reply) { setAble(yes(reply)); });
    if (!m_on) {
        setDid({});
        return;
    }
    const auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Upscaler"_s, u"io.github.oncrumpet.Upscaler"_s, u"state"_s);
    ask(call, [this](const QDBusMessage &reply) {
        // Without an answer it does not run, and nothing is known.
        if (!m_on || reply.type() != QDBusMessage::ReplyMessage) {
            setDid({});
            return;
        }
        const auto state = QJsonDocument::fromJson(reply.arguments().value(0).toString().toUtf8()).object();
        setDid(decide::howVideoDid(state.toVariantMap()));
    });
}

void Sharper::setAble(bool able)
{
    if (able == m_able)
        return;
    m_able = able;
    Q_EMIT changed();
}

void Sharper::setDid(const QString &did)
{
    if (did == m_did)
        return;
    m_did = did;
    Q_EMIT changed();
}
