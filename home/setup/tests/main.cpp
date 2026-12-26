#include "../../src/pictures.h"
#include <QGuiApplication>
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
        Pictures::provideTo(engine, QStringLiteral(QUICK_TEST_SOURCE_DIR "/../../ui"));
        auto *device = QQmlPropertyMap::create(engine);
        device->insert({{"size", 1.0}, {"contrast", false}, {"calm", true}, {"ownHome", true}, {"liked", QStringList()}});
        device->insert("like", QVariant::fromValue(engine->evaluate("(d => (id, on) => { d.liked = [...d.liked.filter(o => o !== id), ...on ? [id] : []] })").call({engine->newQObject(device)})));
        engine->rootContext()->setContextProperty("device", device);
    }
};
int main(int count, char *words[])
{
    // Drawing the signs needs one with windows.
    QGuiApplication app(count, words);
    Given given;
    return quick_test_main_with_setup(count, words, "buttons", QUICK_TEST_SOURCE_DIR, &given);
}
#include "main.moc"
