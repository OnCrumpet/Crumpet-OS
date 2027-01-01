#include "night.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusObjectPath>
#include <QFile>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace {
const QString unit = u"crumpet-night-sound.service"_s;
QDBusMessage call(const QString &method)
{
    return QDBusMessage::createMethodCall(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s, method);
}
}

Night::Night(const QString &part, QObject *parent)
    : QObject(parent)
    , m_able(QFile::exists(part))
    , m_settings(u"crumpet-home"_s, u"settings"_s)
{
    if (m_able)
        tell(on());
}

void Night::setOn(bool on)
{
    if (!m_able || on == this->on())
        return;
    m_settings.setValue("night", on);
    tell(on);
    Q_EMIT changed();
}

void Night::tell(bool start)
{
    const int turn = ++m_turn;
    auto message = call(start ? u"StartUnit"_s : u"StopUnit"_s);
    message << unit << u"replace"_s;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, start, turn] {
        // That it was asked to start says nothing yet: it may stop at once.
        if (start && turn == m_turn)
            QTimer::singleShot(watcher->isError() ? 0 : 3000, this, [this, turn] { if (turn == m_turn) check(); });
        watcher->deleteLater();
    });
}

void Night::check()
{
    const int turn = m_turn;
    auto message = call(u"ListUnitsByNames"_s);
    message << QStringList{unit};
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, turn] {
        watcher->deleteLater();
        if (turn != m_turn)
            return;
        // Name, words, whether it is loaded, and then how it is.
        QString state;
        const auto list = watcher->reply().arguments().value(0).value<QDBusArgument>();
        if (watcher->reply().type() == QDBusMessage::ReplyMessage && list.currentType() == QDBusArgument::ArrayType) {
            list.beginArray();
            if (!list.atEnd()) {
                QString name, words, loaded;
                list.beginStructure();
                list >> name >> words >> loaded >> state;
            }
        }
        if (state == "active"_L1 || state == "activating"_L1)
            return;
        m_settings.setValue("night", false);
        tell(false); // Or it would be tried again behind the switch that says off.
        Q_EMIT changed();
        Q_EMIT couldNot();
    });
}
