// What the person chose for the home screen counts here too: ui/Look.qml asks "device" for it. It is
// read again each time this app comes to the front, since Help may have led there to change it.
#pragma once
#include <QLocale>
#include <QObject>
#include <QSettings>

class Looks : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal size MEMBER m_size NOTIFY changed)
    Q_PROPERTY(bool calm MEMBER m_calm NOTIFY changed)
    Q_PROPERTY(bool contrast MEMBER m_contrast NOTIFY changed)
    Q_PROPERTY(QString colour MEMBER m_colour NOTIFY changed)
    /// As Arabic is written: the first one of a row is on the right then.
    Q_PROPERTY(bool rightToLeft READ rightToLeft CONSTANT)
public:
    explicit Looks(QObject *parent = nullptr) : QObject(parent) { read(); }
    static bool rightToLeft() { return QLocale().textDirection() == Qt::RightToLeft; }
    void read()
    {
        const QSettings home(QStringLiteral("crumpet-home"), QStringLiteral("settings"));
        m_size = qBound(0.8, home.value("size", 1.0).toDouble(), 1.6);
        m_calm = home.value("calm", false).toBool();
        m_contrast = home.value("contrast", false).toBool();
        m_colour = home.value("colour").toString();
        Q_EMIT changed();
    }
Q_SIGNALS:
    void changed();

private:
    qreal m_size = 1;
    bool m_calm = false, m_contrast = false;
    QString m_colour;
};
