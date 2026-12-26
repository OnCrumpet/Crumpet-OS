// How large everything is and how strong its contrast, from the first setup's second page on.
// Look.qml asks for these under the name "device", as it does on the home screen.
#pragma once
#include <QObject>
#include <QSettings>

class Looks : public QObject
{
    Q_OBJECT
    /// 1 to 1.6, as in the home screen's settings.
    Q_PROPERTY(qreal size MEMBER m_size WRITE setSize NOTIFY changed)
    Q_PROPERTY(bool contrast MEMBER m_contrast WRITE setContrast NOTIFY changed)
    Q_PROPERTY(bool calm MEMBER m_calm CONSTANT)
    /// What the home screen shows before the apps, as Device::liked there.
    Q_PROPERTY(QStringList liked READ liked NOTIFY changed)
    /// Whether Crumpet's own home screen follows. Plasma Bigscreen's letters have one size, and it
    /// lacks the keys that the last page tells about.
    Q_PROPERTY(bool ownHome MEMBER m_ownHome NOTIFY changed)
public:
    /// For "tv", "phone" or "desk".
    explicit Looks(const QString &edition, QObject *parent = nullptr);
    void setSize(qreal size);
    QStringList liked() const { return m_home.value("liked").toStringList(); }
    Q_INVOKABLE void like(const QString &id, bool on);
    void setContrast(bool contrast);
    /// What comes after the setup reads the screen aloud as well: on a TV, Crumpet's own home screen
    /// is the only one that does. On a computer Plasma starts Orca, as from its own settings.
    Q_INVOKABLE void readAloud(bool on);
Q_SIGNALS:
    void changed();

private:
    const bool m_tv;
    QSettings m_home; ///< of Crumpet's own home screen for the TV
    qreal m_size = 1;
    bool m_contrast = false, m_calm = false, m_ownHome = false, m_switched = false;
};
