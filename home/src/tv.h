// The TV at the other end of the HDMI cable, over CEC: its remote moves through the home screen
// and apps, and the two are turned on and off together. The kernel makes keys of what the remote
// sends (which ones is in 70-crumpet-tv-remote.hwdb), so apps get them like those of a keyboard.
#pragma once
#include "cec.h"
#include <QElapsedTimer>
#include <QHash>
#include <QDBusUnixFileDescriptor>
#include <QObject>
#include <QSettings>
#include <QTimer>

class Tv : public QObject
{
    Q_OBJECT
    /// There is something here that can talk to a TV.
    Q_PROPERTY(bool able READ able NOTIFY changed)
    /// A TV answered.
    Q_PROPERTY(bool found READ found NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    /// It is turned on when this device starts or wakes up.
    Q_PROPERTY(bool wakes READ wakes WRITE setWakes NOTIFY changed)
    /// It is turned off when this device is.
    Q_PROPERTY(bool rests READ rests WRITE setRests NOTIFY changed)
    /// This device goes to sleep when the TV is turned off.
    Q_PROPERTY(bool follows READ follows WRITE setFollows NOTIFY changed)
public:
    explicit Tv(QObject *parent = nullptr);
    ~Tv() override;
    bool able() const { return !m_wires.isEmpty(); }
    bool found() const;
    QString name() const;
    bool wakes() const { return m_settings.value("tv-wakes", true).toBool(); }
    void setWakes(bool on) { set("tv-wakes", on); }
    bool rests() const { return m_settings.value("tv-rests", true).toBool(); }
    void setRests(bool on) { set("tv-rests", on); }
    bool follows() const { return m_settings.value("tv-follows", false).toBool(); }
    void setFollows(bool on) { set("tv-follows", on); }
    /// Asks again whether a TV is there.
    Q_INVOKABLE void ask();
    /// Turns the TV on, and has it show this device.
    Q_INVOKABLE void show();
Q_SIGNALS:
    void changed();
    void home();
    void menu();
    /// Whether it showed this device until then.
    void turnedOff(bool shown);
    /// The device is going to sleep.
    void slept();

private:
    struct Wire;
    void set(const QString &what, bool on);
    void look();
    void read(const QString &path);
    void news(const QString &path);
    void settle(Wire *wire);
    void join(Wire *wire);
    void show(Wire *wire);
    void say(Wire *wire, const QList<cec::Message> &all);
    int socket() const;
    void startAdapters();
    void holdBack();
    void leave();
private Q_SLOTS:
    void sleeping(bool begins);
    void turningOff(bool begins, const QVariantMap &how);

private:
    QHash<QString, Wire *> m_wires;
    QSettings m_settings;
    QElapsedTimer m_clock;
    qint64 m_showUntil = -1, m_offSince = -1;
    QTimer m_soon, m_again;
    /// While this is open, the device waits a moment before it sleeps or turns off.
    QDBusUnixFileDescriptor m_wait;
};
