#include "notices.h"
#include <QDBusConnection>
#include <QTextDocumentFragment>

using namespace Qt::StringLiterals;

Notices::Notices(bool answers, QObject *parent)
    : QObject(parent)
    , m_answers(answers)
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/freedesktop/Notifications"_s, this, QDBusConnection::ExportScriptableContents);
    if (!bus.registerService(u"org.freedesktop.Notifications"_s))
        qWarning("Something else shows notifications already");
}

uint Notices::Notify(const QString &app, uint replaces, const QString &icon, const QString &title, const QString &text, const QStringList &answers, const QVariantMap &hints, int)
{
    const uint id = replaces ? replaces : ++m_last;
    const QString entry = hints[u"desktop-entry"_s].toString();
    const QString picture = !icon.isEmpty() ? icon : hints.contains(u"image-path"_s) ? hints[u"image-path"_s].toString() : entry;
    // The first is the standard's name for it, the second what KDE's telephone sends.
    const QString kind = hints[u"category"_s].toString();
    const bool rings = kind == "call.incoming"_L1 || kind == "x-kde.incoming-call"_L1;
    // Apps may send markup. On a TV it is plain text, and a link could not be followed.
    // Cut before it is read, as an app can send any amount.
    Q_EMIT shown(id, picture.startsWith("file://"_L1) ? picture.mid(7) : picture, (title.isEmpty() ? app : title).left(150),
                 QTextDocumentFragment::fromHtml(text.left(4000)).toPlainText().left(300), hints[u"urgency"_s].toInt() == 2,
                 m_answers ? answers.mid(0, 12) : QStringList(), entry, rings, app.left(150), hints[u"transient"_s].toBool());
    return id;
}

void Notices::CloseNotification(uint id)
{
    Q_EMIT withdrawn(id);
    Q_EMIT NotificationClosed(id, 3);
}

void Notices::gone(uint id, bool closed)
{
    Q_EMIT NotificationClosed(id, closed ? 2 : 1);
}

void Notices::answer(uint id, const QString &key)
{
    Q_EMIT ActionInvoked(id, key);
}

QString Notices::GetServerInformation(QString &vendor, QString &version, QString &spec) const
{
    vendor = u"OnCrumpet"_s;
    version = u"1"_s;
    spec = u"1.2"_s;
    return u"Crumpet Home"_s;
}
