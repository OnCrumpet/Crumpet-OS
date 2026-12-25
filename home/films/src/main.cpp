// crumpet-films: films and series with their covers on a TV, with a remote. See ../README.md.
#include "../../photos/src/film.h"
#include "../../photos/src/looks.h"
#include "../../photos/src/single.h"
#include "../../setup/src/setup.h"
#include "../../src/aloud.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "covers.h"
#include "library.h"
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QSocketNotifier>
#include <csignal>
#include <sys/eventfd.h>

using namespace Qt::StringLiterals;

// Being told to stop also has to close the sticks and shared folders, which cannot be done inside a signal.
static int told = -1;
static void tell(int)
{
    eventfd_write(told, 1);
}

/// Opens Files, where shared folders are found and their passwords typed.
class Neighbour : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool files READ files CONSTANT)
public:
    bool files() const { return bool(KService::serviceByDesktopName(u"io.github.oncrumpet.files"_s)); }
    Q_INVOKABLE void openFiles()
    {
        if (const auto service = KService::serviceByDesktopName(u"io.github.oncrumpet.files"_s))
            (new KIO::ApplicationLauncherJob(service))->start();
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-films"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.films"_s);
    // While a film plays, its own window is the only one.
    app.setQuitOnLastWindowClosed(false);
    // KDE's jobs would end the app when they are done, such as looking at a shared folder again.
    app.setQuitLockEnabled(false);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/, photos/ and films/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);

    Single single(u"films"_s);
    if (single.handOver({}))
        return 0;

    // The device's language and keyboard, also to type a name with a remote in its own letters.
    Setup place(line.value(from) + u"/setup"_s, {line.value(from) + u"/films/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    Aloud aloud;
    aloud.setLanguage(place.property("language").toString());
    Looks looks;
    Pads pads(false);
    Neighbour neighbour;
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/crumpet-films"_s;
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, line.value(from) + u"/ui"_s);
    auto *covers = new Covers(cache + u"/covers"_s);
    engine.addImageProvider(u"cover"_s, covers); // It is the engine's now.
    auto library = std::make_unique<Library>(covers, QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-films"_s, cache);
    auto film = std::make_unique<Film>();
    QObject::connect(library.get(), &Library::start, film.get(), [&](const QString &path, const QString &title, qint64 at, const QString &around) { film->play(path, title, 0, at, app.desktopFileName(), around); });
    QObject::connect(film.get(), &Film::reached, library.get(), &Library::reached);
    // Not at once: the film is only over for the player when this returns, and the next part may start.
    QObject::connect(film.get(), &Film::ended, library.get(), &Library::ended, Qt::QueuedConnection);

    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"place"_s, &place);
    context->setContextProperty(u"aloud"_s, &aloud);
    context->setContextProperty(u"library"_s, library.get());
    context->setContextProperty(u"film"_s, film.get());
    context->setContextProperty(u"neighbour"_s, &neighbour);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/films/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    film->setWindow(window);
    QObject::connect(&single, &Single::asked, window, [&] {
        film->stop();
        window->requestActivate();
    });
    told = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(told, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, tell);
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    const int how = app.exec();
    single.leave();
    film.reset(); // Before the shared folder that it plays from is let go.
    delete window; // It would stay on the screen, asking a library that is gone.
    // A drive that stopped answering can hold a thread for minutes. All that matters is written down.
    if (!library->leave())
        std::_Exit(how);
    return how;
}
#include "main.moc"
