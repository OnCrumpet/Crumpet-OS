// Whether the lock screen asks for a PIN. The system keeps it (crumpet-os-protect), not this program.
#pragma once
#include <QObject>

class Pin : public QObject
{
    Q_OBJECT
    /// This system can keep one.
    Q_PROPERTY(bool can READ can CONSTANT)
    Q_PROPERTY(bool on MEMBER m_on NOTIFY changed)
public:
    explicit Pin(QObject *parent = nullptr);
    bool can() const { return !m_program.isEmpty(); }
    /// An empty one is none. `old` is the one there was. Answers with chosen().
    Q_INVOKABLE void choose(const QString &pin, const QString &old);
Q_SIGNALS:
    void changed();
    /// `trouble` says why not, and is empty if it was kept.
    void chosen(const QString &trouble);
private:
    void look();
    QString m_program;
    bool m_on = false;
};
