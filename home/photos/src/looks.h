// What the person chose for the home screen counts here too: the size of everything, whether it
// moves, and stronger contrast. ui/Look.qml asks "device" for it.
#pragma once
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QFile>
#include <QLocale>
#include <QObject>
#include <QSettings>
#include <QStandardPaths>

class Looks : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal size MEMBER m_size CONSTANT)
    Q_PROPERTY(bool calm MEMBER m_calm CONSTANT)
    Q_PROPERTY(bool contrast MEMBER m_contrast CONSTANT)
    /// As Arabic is written: the first one of a row is on the right then.
    Q_PROPERTY(bool rightToLeft READ rightToLeft CONSTANT)
    /// What the app that takes photos from a phone is called on the home screen, "" if there is none.
    Q_PROPERTY(QString phoneApp READ phoneApp CONSTANT)
    /// The screen is not to go dark, as nobody presses anything now and that is right.
    Q_PROPERTY(bool awake READ awake WRITE setAwake NOTIFY awakeChanged)
public:
    explicit Looks(QObject *parent = nullptr) : QObject(parent)
    {
        const QSettings home(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/crumpet-home/settings.conf"), QSettings::IniFormat);
        m_size = qBound(0.8, home.value("size", 1.0).toDouble(), 1.3);
        m_calm = home.value("calm", false).toBool();
        m_contrast = home.value("contrast", false).toBool();
    }
    bool rightToLeft() const { return QLocale().textDirection() == Qt::RightToLeft; }
    QString phoneApp() const
    {
        QFile file(QStandardPaths::locate(QStandardPaths::ApplicationsLocation, QStringLiteral("io.github.oncrumpet.remote.desktop")));
        if (file.fileName().isEmpty() || !file.open(QIODevice::ReadOnly))
            return {};
        const QByteArray own = "Name[" + QLocale::languageToCode(QLocale().language()).toLatin1() + "]=";
        QByteArray name;
        while (!file.atEnd()) {
            const QByteArray line = file.readLine().trimmed();
            if (line.startsWith(own))
                return QString::fromUtf8(line.mid(own.size()));
            if (name.isEmpty() && line.startsWith("Name="))
                name = line.mid(5);
        }
        return QString::fromUtf8(name);
    }
    bool awake() const { return m_awake; }
    void setAwake(bool awake)
    {
        if (awake == m_awake)
            return;
        m_awake = awake;
        const QString name = QStringLiteral("org.freedesktop.ScreenSaver");
        auto call = QDBusMessage::createMethodCall(name, QStringLiteral("/ScreenSaver"), name, awake ? QStringLiteral("Inhibit") : QStringLiteral("UnInhibit"));
        if (awake) {
            call << QStringLiteral("Crumpet Photos") << tr("Showing photos and videos");
            const QDBusReply<uint> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 1000);
            m_ticket = reply.isValid() ? reply.value() : 0; // Without one, nothing here turns the screen off.
        } else if (m_ticket) {
            QDBusConnection::sessionBus().asyncCall(call << m_ticket);
        }
        Q_EMIT awakeChanged();
    }
Q_SIGNALS:
    void awakeChanged();
private:
    qreal m_size = 1;
    bool m_calm = false, m_contrast = false, m_awake = false;
    uint m_ticket = 0;
};
