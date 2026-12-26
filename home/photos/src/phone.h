// The way to send photos here from a phone: another app of the system, "Phone as remote" (remote/).
#pragma once
#include <QObject>
#include <QTimer>
#include <functional>

class QWindow;

class Phone : public QObject
{
    Q_OBJECT
    /// What that app is called on the home screen. "" if there is none, or if a child has the TV:
    /// it lets phones in, so the home screen does not offer it to them either (docs/FAMILY.md).
    Q_PROPERTY(QString app READ app NOTIFY appChanged)
    /// Whether nobody here is a child. Until that is known, no.
    Q_PROPERTY(bool grown READ grown NOTIFY appChanged)
public:
    /// In milliseconds: how long to wait for the children's service, and when to ask it again after that.
    explicit Phone(int patience = 8000, int again = 10000, QObject *parent = nullptr);
    QString app() const { return m_app; }
    bool grown() const { return m_grown; }
    /// Looks again. Somebody else may have the TV by now.
    Q_INVOKABLE void look();
    /// Opens it, in front of `from`.
    Q_INVOKABLE void open(QWindow *from);
Q_SIGNALS:
    void appChanged();
    void cannotOpen(const QString &name);

private:
    enum class Who { Grown, Child, Silence };
    /// Child also when nobody said yet who is there.
    void askWhoIsThere(const std::function<void(Who)> &then);
    void setApp(Who who);
    void start(const QString &token);
    QString m_app;
    bool m_grown = false;
    const int m_patience;
    QTimer m_again;
    bool m_opening = false;
};
