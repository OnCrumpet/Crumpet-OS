// Whether the picture turns along when the device is held another way, and the lock for that.
//
// KWin does the turning: it listens to the sensor and turns the built-in screen, and apps notice as they would with any
// other change of the screen. Here is only the switch. It is not made with KDE's libkscreen, because that
// leaves out of a request what seems to be so already: see setLocked().
#pragma once
#include <QObject>
#include <memory>

class Turning : public QObject
{
    Q_OBJECT
    /// There is a built-in screen and a sensor that feels how it is held. Without both nothing is to be seen of this.
    Q_PROPERTY(bool able READ able NOTIFY changed)
    /// It stays as it is, however the device is held.
    Q_PROPERTY(bool locked READ locked WRITE setLocked NOTIFY changed)
    /// As the numbers of Wayland: 0 as it was built in, 1 to 3 a quarter turn more each.
    Q_PROPERTY(int turned READ turned NOTIFY changed)
public:
    enum class When { InTabletMode = 1, Always = 2 };
    /// When to turn once it is not locked. A computer with its keyboard in front of it must not.
    explicit Turning(When when, QObject *parent = nullptr);
    ~Turning() override;
    bool able() const;
    bool locked() const;
    int turned() const;
    /// Locks it as it is now, or lets it turn.
    void setLocked(bool locked);
Q_SIGNALS:
    void changed();
    void couldNot(const QString &why);

private:
    void ask(bool lock);
    struct Parts;
    std::unique_ptr<Parts> m;
};
