// The page "Lock password" in System Settings: whether the lock screen asks for a password, and which.
#pragma once
#include "pin.h"
#include "words.h"
#include <KQuickConfigModule>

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
