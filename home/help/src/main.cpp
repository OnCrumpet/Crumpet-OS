// crumpet-help: answers for who is stuck, on this device and without a network. See ../README.md.
#include "../../photos/src/words.h"
#include "../../src/aloud.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "help.h"
#include "looks.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-help"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.help"_s);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/ and help/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);
    const QString share = line.value(from);

    const Words words(share + u"/help/words"_s);
    Looks looks;
    Pads pads(false);
    Aloud aloud;
    aloud.setLanguage(QLocale().name());
    Help help(share + u"/help/answers"_s);
    // Help may have led to the settings, and another may be holding the remote by now.
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &help, [&](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            aloud.hush();
            return;
        }
        looks.read();
        aloud.readAgain();
        help.look();
    });

    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"aloud"_s, &aloud);
    context->setContextProperty(u"help"_s, &help);
    engine.load(QUrl::fromLocalFile(share + u"/help/Main.qml"_s));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
