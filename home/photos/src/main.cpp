// crumpet-photos: photos and home videos on a TV, with a remote. See ../README.md.
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "film.h"
#include "homepicture.h"
#include "library.h"
#include "looks.h"
#include "phone.h"
#include "pictures.h"
#include "single.h"
#include "words.h"
#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSocketNotifier>
#include <QUrl>
#include <csignal>
#include <sys/eventfd.h>

using namespace Qt::StringLiterals;

// Being told to stop also has to close the sticks, which cannot be done inside a signal.
static int told = -1;
static void tell(int)
{
    eventfd_write(told, 1);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-photos"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.photos"_s);
    // While a video plays, its own window is the only one.
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser line;
    line.addPositionalArgument(u"file"_s, u"A photo, a video or a folder to show."_s);
    const QCommandLineOption from(u"from"_s, u"The folder with ui/ and photos/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);
    const QStringList files = line.positionalArguments();
    const QUrl asked = files.isEmpty() ? QUrl() : QUrl::fromUserInput(files.first(), QDir::currentPath(), QUrl::AssumeLocalFile);

    // One is enough: it gets what this one was asked for.
    Single single(u"photos"_s);
    if (single.handOver(asked))
        return 0;

    const Words words(line.value(from) + u"/photos/words"_s);
    Looks looks;
    Pads pads(false);
    Library library;
    if (asked.isLocalFile())
        library.show(asked.toLocalFile());
    Film film;
    Phone phone;
    HomePicture homePicture;
    phone.look();
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, line.value(from) + u"/ui"_s);
    photo::provideTo(&engine);
    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"library"_s, &library);
    context->setContextProperty(u"film"_s, &film);
    context->setContextProperty(u"phone"_s, &phone);
    context->setContextProperty(u"homePicture"_s, &homePicture);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/photos/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    film.setWindow(window);
    QObject::connect(&single, &Single::asked, window, [&](const QUrl &file) {
        film.stop();
        if (file.isLocalFile())
            library.show(file.toLocalFile());
        window->requestActivate();
    });
    told = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(told, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, tell);
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    const int how = app.exec();
    single.leave();
    return how;
}
