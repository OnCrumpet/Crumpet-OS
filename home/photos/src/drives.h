// USB sticks, memory cards and disks that are plugged in. They are opened for reading only, so
// they can be pulled out at any time without harm.
#pragma once
#include <QDBusObjectPath>
#include <QHash>
#include <QObject>
#include <QTimer>

struct Drive {
    QString id;   // Its place on the bus
    QString name;
    QString path; // Where its files are
    bool operator==(const Drive &) const = default;
};

class Drives : public QObject
{
    Q_OBJECT
public:
    explicit Drives(QObject *parent = nullptr);
    ~Drives() override;
    QList<Drive> list() const { return m_list; }
Q_SIGNALS:
    void changed();
    void cannotOpen(const QString &name, const QString &why);
    void opened(); // Or not: udisks has answered.
private Q_SLOTS:
    void soon() { m_soon.start(); }
private:
    void look();
    void open(const QString &id, const QString &name);
    QList<Drive> m_list;
    QHash<QString, bool> m_asked; // Those this program opened, or tried to: true if it did.
    int m_opening = 0;            // How many udisks has not answered about yet
    QTimer m_soon;
};
