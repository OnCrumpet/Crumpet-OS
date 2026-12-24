#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlPropertyMap>
#include <QtQuickTest>

/// What ui/Look.qml asks of a device, which only a program can give it.
class Given : public QObject
{
    Q_OBJECT
public Q_SLOTS:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        auto *device = QQmlPropertyMap::create(engine);
        device->insert({{"size", 1.0}, {"contrast", false}, {"calm", true}});
        engine->rootContext()->setContextProperty("device", device);
    }
};
QUICK_TEST_MAIN_WITH_SETUP(buttons, Given)
#include "main.moc"
