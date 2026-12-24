// What the person chose for the home screen counts here too. ui/Look.qml asks "device" for it.
#pragma once
#include <QObject>
#include <QSettings>
#include <QStandardPaths>

class Looks : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal size MEMBER m_size CONSTANT)
    Q_PROPERTY(bool calm MEMBER m_calm CONSTANT)
    Q_PROPERTY(bool contrast MEMBER m_contrast CONSTANT)
    Q_PROPERTY(QString colour MEMBER m_colour CONSTANT)
public:
    explicit Looks(QObject *parent = nullptr) : QObject(parent)
    {
        const QSettings home(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/crumpet-home/settings.conf"), QSettings::IniFormat);
        m_size = qBound(0.8, home.value("size", 1.0).toDouble(), 1.6);
        m_calm = home.value("calm", false).toBool();
        m_contrast = home.value("contrast", false).toBool();
        m_colour = home.value("colour", "orange").toString();
    }

private:
    qreal m_size = 1;
    bool m_calm = false, m_contrast = false;
    QString m_colour;
};
