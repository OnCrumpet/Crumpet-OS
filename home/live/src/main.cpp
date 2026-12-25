// crumpet-live: television from an aerial, with a remote. See ../README.md.
//   crumpet-live          the app
//   crumpet-live --guide  fetches the guide, without a window, and ends
//   crumpet-live --find   looks for channels, without a window, and lists them
#include "../../photos/src/looks.h"
#include "../../photos/src/single.h"
#include "../../setup/src/setup.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "live.h"
#include "remote.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <clocale>
#include <csignal>
#include <sys/eventfd.h>

using namespace Qt::StringLiterals;

static int told = -1;
static void tell(int)
{
    eventfd_write(told, 1);
}

int main(int argc, char **argv)
{
    if (argc == 2 && qstrcmp(argv[1], "--guide") == 0) {
        QCoreApplication app(argc, argv);
        Live live;
        QTimer::singleShot(0, &app, [&] { live.fetchGuide([] { QCoreApplication::quit(); }); });
        return app.exec();
    }
    if (argc == 2 && qstrcmp(argv[1], "--find") == 0) {
        QCoreApplication app(argc, argv);
        Live live;
        QObject::connect(&live, &Live::troubleChanged, &app, [&] {
            if (const QString what = live.property("trouble").toString(); !what.isEmpty()) {
                std::fprintf(stderr, "%s\n", qPrintable(what));
                QCoreApplication::exit(1);
            }
        });
        QObject::connect(&live, &Live::searched, &app, [&](bool good) {
            for (const QVariant &one : live.everyChannel())
                std::printf("%s\t%s\n", qPrintable(one.toMap()[u"number"_s].toString()), qPrintable(one.toMap()[u"name"_s].toString()));
            QCoreApplication::exit(good ? 0 : 1);
        });
        QTimer::singleShot(0, &app, [&] { live.search(false); });
        return app.exec();
    }
    // mpv draws with it.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication app(argc, argv);
    // mpv reads numbers, and refuses to work where 0.5 is written 0,5.
    std::setlocale(LC_NUMERIC, "C");
    app.setApplicationName(u"crumpet-live"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.live"_s);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/ and live/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);

    Single single(u"live"_s);
    if (single.handOver({}))
        return 0;

    // The formats of the language and country together. The system does not have every pair, and LANG then
    // names another country.
    Setup place(line.value(from) + u"/setup"_s, {line.value(from) + u"/live/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    Looks looks;
    Pads pads(false);
    Live live;
    new RemoteApp(&live);
    new RemotePlayer(&live);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/mpris/MediaPlayer2"_s, &live);
    bus.registerService(u"org.mpris.MediaPlayer2.crumpetlive"_s);

    qmlRegisterType<Picture>("Crumpet.Live", 1, 0, "Picture");
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, line.value(from) + u"/ui"_s);
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"live"_s, &live);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/live/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(&single, &Single::asked, window, [window] { window->requestActivate(); });
    told = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(told, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, tell);
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    const int how = app.exec();
    single.leave();
    return how;
}
