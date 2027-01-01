#include "magnifier.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QTimer>
#include <QtMath>

using namespace Qt::StringLiterals;

Magnifier::Magnifier(QObject *parent)
    : QObject(parent)
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    look();
}

qreal Magnifier::sizeOf(int level) { return std::pow(step, level); }

void Magnifier::setOffered(bool offered)
{
    m_settings.setValue("magnifier", offered);
    Q_EMIT changed();
}

int Magnifier::levelIn(const QString &says)
{
    const QStringList lines = says.split(u'\n');
    for (const QString &line : lines)
        if (line.startsWith("targetZoom: "_L1)) {
            bool is = false;
            const double zoom = line.mid(12).toDouble(&is);
            return is && zoom >= 1 ? qRound(std::log(zoom) / std::log(step)) : -1;
        }
    return -1;
}

void Magnifier::look()
{
    const int turn = m_turn;
    auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s, u"supportInformation"_s);
    call << u"zoom"_s;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, turn] {
        watcher->deleteLater();
        const QDBusPendingReply<QString> reply = *watcher;
        const int level = reply.isError() ? -1 : levelIn(reply.value());
        // It was changed since this was asked.
        if (turn != m_turn && m_able)
            return;
        const bool able = level >= 0;
        if (able == m_able && level == m_level)
            return;
        m_able = able;
        m_level = qMax(0, level);
        // Made larger with a keyboard, or by an earlier start: the quick menu has to be able to undo it.
        if (m_level && !offered())
            m_settings.setValue("magnifier", true);
        Q_EMIT changed();
    });
}

void Magnifier::setLevel(int level)
{
    level = qBound(0, level, most);
    if (!m_able || level == m_level)
        return;
    ++m_turn;
    if (level)
        for (; m_level != level; m_level += m_level < level ? 1 : -1)
            press(m_level < level ? u"view_zoom_in"_s : u"view_zoom_out"_s);
    else
        press(u"view_actual_size"_s);
    m_level = level;
    Q_EMIT changed();
}

/// As if its key was pressed. KWin takes them in the order in which they come.
void Magnifier::press(const QString &what)
{
    auto call = QDBusMessage::createMethodCall(u"org.kde.kglobalaccel"_s, u"/component/kwin"_s, u"org.kde.kglobalaccel.Component"_s, u"invokeShortcut"_s);
    call << what;
    QDBusConnection::sessionBus().asyncCall(call);
}
