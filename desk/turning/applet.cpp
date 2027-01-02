#include "applet.h"
#include <KPluginFactory>
#include <QCoreApplication>

TurningApplet::TurningApplet(QObject *parent, const KPluginMetaData &data, const QVariantList &args)
    : Plasma::Applet(parent, data, args)
    , m_words({"main"})
    , m_turning(Turning::When::InTabletMode)
{
    QCoreApplication::installTranslator(&m_words);
}

TurningApplet::~TurningApplet()
{
    QCoreApplication::removeTranslator(&m_words);
}

K_PLUGIN_CLASS_WITH_JSON(TurningApplet, "metadata.json")
#include "applet.moc"
