// "Sharper video": whether KWin makes 1080p video sharper on a 4K screen. KWin does the work
// (docs/UPSCALER.md). This writes down what the person wants, tells KWin, and asks how it went.
#pragma once
#include <QObject>
#include <functional>

class QDBusMessage;

class Sharper : public QObject
{
    Q_OBJECT
    /// This device has it, and its graphics chip can draw it at all.
    Q_PROPERTY(bool able MEMBER m_able NOTIFY changed)
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// The left half stays as it was, to see the difference.
    Q_PROPERTY(bool compares READ compares WRITE setCompares NOTIFY changed)
    /// How the last video did: "fsrcnnx", "anime4k" or "lanczos" for the filter it had, "slow",
    /// "broken", "waiting" when there was none yet, or empty while that is not known.
    Q_PROPERTY(QString did MEMBER m_did NOTIFY changed)
public:
    explicit Sharper(QObject *parent = nullptr);
    bool on() const { return m_on; }
    void setOn(bool on);
    bool compares() const { return m_compares; }
    void setCompares(bool compare);
    /// Asks KWin how it is now.
    Q_INVOKABLE void look();
Q_SIGNALS:
    void changed();
    /// It was asked for, and KWin could not start it. It is off again.
    void couldNot();
    /// What was chosen could not be written down, so at the next start it is as before.
    void couldNotKeep();

private:
    void read();
    /// Whether it could be written down.
    bool write(const QString &group, const QString &key, bool value);
    void ask(const QDBusMessage &what, const std::function<void(const QDBusMessage &)> &then);
    void tell(const QString &what, const std::function<void(const QDBusMessage &)> &then);
    void setAble(bool able);
    void setDid(const QString &did);
    bool m_able = false, m_on = false, m_compares = false;
    /// Switched off, although the file still says on.
    bool m_offForNow = false;
    QString m_did;
};
