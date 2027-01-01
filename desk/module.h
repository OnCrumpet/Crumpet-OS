// The page "Lock password" in System Settings: whether the lock screen asks for a password, and which.
#pragma once
#include "pin.h"
#include <KQuickConfigModule>
#include <QHash>
#include <QTranslator>

/// The texts of this page and of what the system answers. System Settings has many pages in one
/// program, so it leaves those of all others alone.
class Words : public QTranslator
{
    Q_OBJECT
public:
    explicit Words(QObject *parent);
    QString translate(const char *context, const char *text, const char *, int) const override;
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    void read(const QString &language);
    QHash<QString, QString> m_words;
};

class LockModule : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(Pin *lock READ lock CONSTANT)
public:
    LockModule(QObject *parent, const KPluginMetaData &data);
    ~LockModule() override;
    Pin *lock() { return &m_lock; }

private:
    Words m_words;
    Pin m_lock;
};
