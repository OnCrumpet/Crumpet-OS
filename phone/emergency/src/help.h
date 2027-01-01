// What the page for emergency calls knows. The calling itself is done by emergency-call, a program of its own:
// if this one stops, the call goes on.
#pragma once
#include <QObject>
#include <QProcess>
#include <functional>
#include <QStringList>

class Help : public QObject
{
    Q_OBJECT
    /// Those to offer, the best known here first.
    Q_PROPERTY(QStringList numbers READ numbers NOTIFY numbersChanged)
    /// "", "calling", "ringing", "active", "ended", "failed", or "refused" for a number that is for no emergency.
    Q_PROPERTY(QString state READ state NOTIFY changed)
    /// The one that is called. It can be 112 instead of the one asked for.
    Q_PROPERTY(QString number READ number NOTIFY changed)
    Q_PROPERTY(QString asked READ asked NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    /// The modem did not confirm the end of the call. Only means something once it is "ended", and stays until the next.
    Q_PROPERTY(bool unsure READ unsure NOTIFY changed)
    Q_PROPERTY(bool loud READ loud NOTIFY loudChanged)
public:
    explicit Help(const QString &program, QObject *parent = nullptr);
    ~Help() override;

    Q_INVOKABLE void call(const QString &number);
    Q_INVOKABLE void hangUp();
    /// A key pressed during the call, which the other side hears.
    Q_INVOKABLE void tone(const QString &key);
    /// Back to typing a number.
    Q_INVOKABLE void forget();
    Q_INVOKABLE void setLoud(bool loud);

    QStringList numbers() const { return m_numbers; }
    QString state() const { return m_state; }
    QString number() const { return m_number; }
    QString asked() const { return m_asked; }
    bool busy() const { return m_state == QLatin1String("calling") || m_state == QLatin1String("ringing") || m_state == QLatin1String("active"); }
    bool unsure() const { return m_unsure; }
    bool loud() const { return m_loud; }
Q_SIGNALS:
    void numbersChanged();
    void changed();
    void loudChanged();

private:
    void ask(const QStringList &what, const std::function<void(const QString &said, int code)> &then);
    void read(const QString &line);
    void become(const QString &state);

    const QString m_program;
    QStringList m_numbers{QStringLiteral("112"), QStringLiteral("911")};
    QString m_state, m_number, m_asked;
    QProcess *m_call = nullptr;
    bool m_loud = false, m_sound = false, m_unsure = false, m_ending = false;
};
