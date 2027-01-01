// The code that opens the files after a restart, which crumpet-os-start-code keeps. PinTalk.qml asks for it as for a PIN.
#pragma once
#include <QObject>
#include <functional>

class StartCode : public QObject
{
    Q_OBJECT
    /// This system can have one.
    Q_PROPERTY(bool can READ can CONSTANT)
    Q_PROPERTY(bool on MEMBER m_on NOTIFY changed)
    /// It is being chosen, which takes a while.
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY changed)
    /// The key that opens the files too. It is here from when a code was chosen until somebody has written it down.
    Q_PROPERTY(QString recovery MEMBER m_recovery NOTIFY changed)
public:
    explicit StartCode(QObject *parent = nullptr);
    bool can() const { return !m_program.isEmpty(); }
    Q_INVOKABLE void look();
    /// An empty one is none. `old` is the one there was, or its recovery key. Answers with chosen().
    Q_INVOKABLE void choose(const QString &code, const QString &old);
    Q_INVOKABLE void forgetRecovery();
Q_SIGNALS:
    void changed();
    /// `trouble` says why not, and is empty if it was kept. `wrong`: the old one was neither of the two.
    void chosen(const QString &trouble, bool wrong);
private:
    using Then = std::function<void(bool worked, const QString &said, const QString &trouble)>;
    void run(const QStringList &what, const QStringList &lines, const Then &then);
    QString m_program, m_recovery;
    bool m_on = false, m_busy = false;
};
