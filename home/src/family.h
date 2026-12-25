// Who is at the device: a grown-up or one of the children, and how much of a child's time is
// left. The rules are kept and counted by a service of the system (family/), which also knows
// whether a PIN is right. Here is only what it said last.
#pragma once
#include <QJSValue>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

class Family : public QObject
{
    Q_OBJECT
    /// This system can keep children's profiles.
    Q_PROPERTY(bool works READ works CONSTANT)
    /// It can also keep the PIN that children need.
    Q_PROPERTY(bool canPin READ canPin CONSTANT)
    /// The system asks for a PIN, without which a child could leave.
    Q_PROPERTY(bool hasPin READ hasPin NOTIFY changed)
    /// "grown", a child's id, or empty: nobody has said yet.
    Q_PROPERTY(QString who READ who NOTIFY changed)
    /// The child who is at the device, or null.
    Q_PROPERTY(QVariant child READ child NOTIFY changed)
    /// As in docs/FAMILY.md.
    Q_PROPERTY(QVariantList children READ children NOTIFY changed)
    Q_PROPERTY(QVariantMap rules MEMBER m_now NOTIFY changed)
    /// The screen is dark or the TV is off: this is not time a child used.
    Q_PROPERTY(bool away MEMBER m_away WRITE setAway NOTIFY awayChanged)
public:
    explicit Family(QObject *parent = nullptr);
    bool works() const { return m_works; }
    bool canPin() const { return m_canPin; }
    bool hasPin() const { return m_now.value(QStringLiteral("can")).toBool(); }
    QString who() const { return m_works ? m_now.value(QStringLiteral("who")).toString() : QStringLiteral("grown"); }
    QVariant child() const;
    /// A grown-up lets a phone show something to the child who is there.
    bool lent() const { return !m_now.value(QStringLiteral("lent")).toString().isEmpty() && !child().toMap().isEmpty(); }
    QVariantList children() const { return m_now.value(QStringLiteral("children")).toList(); }
    void setAway(bool away);

    /// Sends a request. `then` is called with an empty text, or with a sentence on why not, and
    /// what the service answered.
    Q_INVOKABLE void ask(const QVariantMap &request, const QJSValue &then = {});
    /// Asks what is so now.
    Q_INVOKABLE void look() { ask({{QStringLiteral("do"), QStringLiteral("status")}}); }
Q_SIGNALS:
    void changed();
    void awayChanged();
    /// So many whole minutes are left. Said once for each of a few numbers.
    void soonOver(int minutes);

private:
    void hear(const QVariantMap &answer);
    QVariantMap m_now;
    QTimer m_again;
    QString m_warnedWho;
    int m_warned = 0;
    bool m_works = false, m_canPin = false, m_away = false;
private Q_SLOTS:
    void sleeping(bool) { look(); }
};
