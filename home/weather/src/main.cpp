// crumpet-weather: the weather, timers and alarms on a TV, with a remote. See ../README.md.
#include "../../setup/src/setup.h"
#include "../../src/aloud.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "clock.h"
#include "looks.h"
#include "single.h"
#include "weather.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QWindow>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-weather"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.weather"_s);

    QCommandLineParser line;
    const QCommandLineOption ringing(u"ringing"_s, u"Something rings, and the home screen does not show it."_s);
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/ and weather/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOptions({ringing, from});
    line.addHelpOption();
    line.process(app);
    const QString share = line.value(from);

    Single single;
    if (single.handOver(line.isSet(ringing)))
        return 0;

    // The device's language, country and keyboard. Typing a name needs them too.
    Setup place(share + u"/setup"_s, {share + u"/words"_s, share + u"/weather/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    Aloud aloud;
    aloud.setLanguage(place.property("language").toString());
    Looks looks;
    Pads pads(false);
    Clock clock(true);
    Weather weather(share + u"/weather"_s, place.property("country").toString(), place.property("zone").toString());

    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    auto *context = engine.rootContext();
    context->setContextProperty(u"place"_s, &place);
    context->setContextProperty(u"aloud"_s, &aloud);
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"bells"_s, &clock);
    context->setContextProperty(u"weather"_s, &weather);
    context->setContextProperty(u"startsRinging"_s, line.isSet(ringing));
    engine.load(QUrl::fromLocalFile(share + u"/weather/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&single, &Single::rings, window, [window] { QMetaObject::invokeMethod(window, "ring"); });
    QObject::connect(&single, &Single::asked, window, &QWindow::requestActivate);
    return app.exec();
}
