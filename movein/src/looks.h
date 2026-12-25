// What the person chose for the system counts here too: the size of everything, whether it moves, and
// stronger contrast. The home screen's Look.qml asks "device" for it.
#pragma once
#include <QFile>
#include <QGuiApplication>
#include <QObject>
#include <QSettings>
#include <QStandardPaths>

class Looks : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal size MEMBER m_size CONSTANT)
    Q_PROPERTY(bool calm MEMBER m_calm CONSTANT)
    Q_PROPERTY(bool contrast MEMBER m_contrast CONSTANT)
    Q_PROPERTY(bool rightToLeft READ rightToLeft NOTIFY spoken)
    Q_PROPERTY(QString edition MEMBER m_edition CONSTANT)     ///< "tv", "phone" or "desk"
public:
    explicit Looks(QObject *parent = nullptr) : QObject(parent)
    {
        QFile edition(QStringLiteral("/usr/lib/crumpet-os/edition"));
        m_edition = edition.open(QFile::ReadOnly) ? QString::fromLatin1(edition.readAll().trimmed()) : QStringLiteral("desk");
        if (qEnvironmentVariableIsSet("CRUMPET_EDITION"))
            m_edition = qEnvironmentVariable("CRUMPET_EDITION"); // To try the others.
        const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const QSettings home(folder + QStringLiteral("/crumpet-home/settings.conf"), QSettings::IniFormat);
        // The first setup writes the size of letters there on a phone and a desk. 10 is the usual one.
        const QSettings plasma(folder + QStringLiteral("/kdeglobals"), QSettings::IniFormat);
        const double points = plasma.value("font").toStringList().value(1).toDouble();
        m_size = qBound(0.8, home.contains("size") ? home.value("size").toDouble() : points > 0 ? points / 10 : 1.0, 1.6);
        m_calm = home.value("calm", false).toBool();
        m_contrast = home.value("contrast", false).toBool();
    }
    bool rightToLeft() const { return QGuiApplication::layoutDirection() == Qt::RightToLeft; }
Q_SIGNALS:
    void spoken();
private:
    qreal m_size = 1;
    bool m_calm = false, m_contrast = false;
    QString m_edition;
};
