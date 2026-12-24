// One of the two PINs that the system keeps (crumpet-os-protect), and whether it is asked for. They
// have nothing to do with each other: one is for the lock screen, the other for changes to the system.
#pragma once
#include <QObject>
#include <functional>

class Pin : public QObject
{
    Q_OBJECT
    /// This system can keep one.
    Q_PROPERTY(bool can READ can CONSTANT)
    Q_PROPERTY(bool on MEMBER m_on NOTIFY changed)
public:
    enum Of { System, LockScreen };
    explicit Pin(Of of, QObject *parent = nullptr);
    bool can() const { return !m_program.isEmpty(); }
    /// It can be chosen elsewhere too: in the first setup, in a terminal, on the repair screen.
    Q_INVOKABLE void look();
    /// An empty one is none. `old` is the one there was. Answers with chosen().
    Q_INVOKABLE void choose(const QString &pin, const QString &old);
    /// What the system says in English, in the language of the screen.
    static QString inWords(const QString &why);
Q_SIGNALS:
    void changed();
    /// `trouble` says why not, and is empty if it was kept. `wrong`: the old one was not the PIN.
    void chosen(const QString &trouble, bool wrong);
private:
    void ask(const std::function<void()> &then);
    void send(const QString &pin, const QString &old);
    QStringList with(const QStringList &what) const { return m_of == LockScreen ? QStringList{QStringLiteral("lock-screen")} + what : what; }
    const Of m_of;
    QString m_program;
    bool m_on = false;
};
