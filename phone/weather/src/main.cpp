// crumpet-weather on a phone: the weather, with a finger. The TV's program of this name has timers
// and alarms too. What both know of the weather is in home/weather/src.
#include "../../../home/setup/src/setup.h"
#include "../../../home/src/pictures.h"
#include "../../../home/weather/src/looks.h"
#include "../../../home/weather/src/single.h"
#include "../../../home/weather/src/weather.h"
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
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/, phone/ and weather/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);
    const QString share = line.value(from);

    Single single;
    if (single.handOver(false))
        return 0;

    // The device's language and country.
    Setup place(share + u"/setup"_s, {share + u"/words"_s, share + u"/phone/words"_s, share + u"/weather/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    Looks looks;
    Weather weather(share + u"/weather"_s, place.property("country").toString(), place.property("zone").toString());

    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    auto *context = engine.rootContext();
    context->setContextProperty(u"place"_s, &place);
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"weather"_s, &weather);
    // Plasma Mobile's home screen knows nothing of it.
    context->setContextProperty(u"homeCanShow"_s, qEnvironmentVariable("XDG_SESSION_DESKTOP") == "crumpet-phone"_L1);
    engine.load(QUrl::fromLocalFile(share + u"/weather/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&single, &Single::asked, window, &QWindow::requestActivate);
    return app.exec();
}
