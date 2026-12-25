// How bright the screen is, and the lamp beside the camera. The kernel has a file for each, and
// logind writes it for whoever is signed in at the device.
#pragma once
#include <QObject>
#include <QTimer>

class Lights : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasScreen READ hasScreen CONSTANT)
    /// 0 to 100. The lowest is still to be seen.
    Q_PROPERTY(int screen READ screen WRITE setScreen NOTIFY changed)
    Q_PROPERTY(bool hasTorch READ hasTorch CONSTANT)
    Q_PROPERTY(bool torch MEMBER m_torch WRITE setTorch NOTIFY changed)
public:
    /// The folder is another one in tests.
    explicit Lights(const QString &folder = QStringLiteral("/sys/class"), QObject *parent = nullptr);
    bool hasScreen() const { return !m_screenName.isEmpty(); }
    bool hasTorch() const { return !m_torchName.isEmpty(); }
    int screen() const { return m_screen; }
    void setScreen(int percent);
    void setTorch(bool on);
Q_SIGNALS:
    void changed();
    void couldNot(const QString &why);

private:
    void write(const QString &kind, const QString &name, uint value);
    QString m_screenName, m_torchName;
    int m_screen = 100;
    uint m_screenMost = 0, m_torchMost = 0;
    bool m_torch = false;
    QTimer m_soon;
};
