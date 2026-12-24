// The phones that may steer this device, kept in the person's own folder. Each has a key of its
// own, so that one can be forgotten without the others noticing.
#pragma once
#include <QDateTime>
#include <QObject>
#include <QVariantList>

struct Phone {
    QString id;
    QString name;
    QByteArray key;
    QDateTime seen;
};

class Phones : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
public:
    explicit Phones(const QString &file, QObject *parent = nullptr);
    /// For the screen: without the keys.
    QVariantList list() const;
    bool isEmpty() const { return m_phones.isEmpty(); }
    /// Empty if it could not be written down, as then it would be forgotten at the next start.
    Phone add(const QString &name);
    const Phone *find(const QString &id) const;
    void saw(const QString &id);
    Q_INVOKABLE void forget(const QString &id);
Q_SIGNALS:
    void changed();
    void forgotten(const QString &id);

private:
    bool save() const;
    QString m_file;
    QList<Phone> m_phones;
};
