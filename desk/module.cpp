#include "module.h"
#include <KPluginFactory>
#include <QCoreApplication>

K_PLUGIN_CLASS_WITH_JSON(LockModule, "kcm_crumpet_lock.json")

LockModule::LockModule(QObject *parent, const KPluginMetaData &data)
    : KQuickConfigModule(parent, data)
    , m_words({"Pin", "LockPassword"})
    , m_lock(Pin::LockScreen)
{
    setButtons(NoAdditionalButton);
    QCoreApplication::installTranslator(&m_words);
}

LockModule::~LockModule()
{
    QCoreApplication::removeTranslator(&m_words);
}

#include "module.moc"
