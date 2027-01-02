// crumpet-radio: radio stations and one's own music on a TV, with a remote. See ../README.md.
#include "../../photos/src/looks.h"
#include "../../photos/src/single.h"
#include "../../setup/src/setup.h"
#include "../../src/aloud.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "cell.h"
#include "covers.h"
#include "../../photos/src/phone.h"
#include "remote.h"
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <csignal>
#include <sys/eventfd.h>

using namespace Qt::StringLiterals;

// Being told to stop also has to close the sticks and shared folders, which cannot be done inside a signal.
static int stopped = -1;
static void stopNow(int)
{
    eventfd_write(stopped, 1);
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
    app.setApplicationName(u"crumpet-radio"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.radio"_s);
    // Music goes on when the window is put away.
    app.setQuitOnLastWindowClosed(false);
    // KDE's jobs would end the app when they are done, such as looking at a shared folder again.
    app.setQuitLockEnabled(false);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/, photos/ and radio/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    const QCommandLineOption servers(u"server"_s, u"Ask this address instead of Radio Browser and every website with podcasts, to try the app."_s, u"address"_s);
    line.addOption(from);
    line.addOption(servers);
    line.addPositionalArgument(u"address"_s, u"radio://KIND opens the stations of that kind, such as radio://news, and radio://podcasts the podcasts."_s, u"[address]"_s);
    line.addHelpOption();
    line.process(app);

    Single single(u"radio"_s);
    const QUrl first(line.positionalArguments().value(0));
    if (single.handOver(first))
        return 0;
    // Whoever writes the address, it can only choose one of the lists that a person can choose too.
    const auto kindOf = [](const QUrl &url) { return url.scheme() == "radio"_L1 && (stations::kinds().contains(url.host()) || url.host() == "podcasts"_L1) ? url.host() : QString(); };

    // The device's language and keyboard, also to type a name with a remote in its own letters.
    Setup place(line.value(from) + u"/setup"_s, {line.value(from) + u"/radio/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    Aloud aloud;
    aloud.setLanguage(place.property("language").toString());
    Looks looks;
    Pads pads(false);
    Neighbour neighbour;
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/crumpet-radio"_s;
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-radio"_s;
    const QString helper = QStringLiteral(HELPER);
    const auto looker = [](const QString &folder) { return cell::around({folder}, false, {}); };
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, line.value(from) + u"/ui"_s);
    auto *covers = new Covers(cache + u"/covers"_s, helper, looker);
    engine.addImageProvider(u"cover"_s, covers); // It is the engine's now.
    auto library = std::make_unique<Library>(covers, data, cache, helper, looker);
    Finder finder(cache, line.values(servers));
    cell::Sound sound(QStringLiteral(SOUND));
    const auto wall = [&](const QStringList &folders, bool net) { return cell::around(folders, net, sound.open()); };
    auto radio = std::make_unique<Radio>(library.get(), &finder, wall, data, line.value(from) + u"/radio/known.json"_s, place.property("country").toString());
    Way way;
    if (const QString server = line.value(servers); !server.isEmpty())
        way = [server](const QString &address) { return server + u"/at/"_s + QString::fromLatin1(QUrl::toPercentEncoding(address)); };
    covers->setWay(way);
    Podcasts podcasts(radio->kept(), radio->marks(), cache, u"https://raw.githubusercontent.com/OnCrumpet/Crumpet-Lists/published-podcasts/podcasts-1.gz"_s, place.property("language").toString(), way);
    radio->setPodcasts(&podcasts);
    Playlists playlists(library.get(), Playlists::folderIn(QStandardPaths::writableLocation(QStandardPaths::MusicLocation), data));
    radio->setPlaylists(&playlists);
    // What its makers keep from children is not there while a child has the device.
    Phone who;
    const auto see = [&] { podcasts.setGrown(who.grown()); Q_EMIT radio->keptChanged(); };
    QObject::connect(&who, &Phone::appChanged, &podcasts, see);

    new RemoteApp(radio.get());
    new RemotePlayer(radio.get());
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(u"/org/mpris/MediaPlayer2"_s, radio.get());
    bus.registerService(u"org.mpris.MediaPlayer2.crumpetradio"_s);

    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"place"_s, &place);
    context->setContextProperty(u"aloud"_s, &aloud);
    context->setContextProperty(u"library"_s, library.get());
    context->setContextProperty(u"radio"_s, radio.get());
    context->setContextProperty(u"podcasts"_s, &podcasts);
    context->setContextProperty(u"who"_s, &who);
    context->setContextProperty(u"playlists"_s, &playlists);
    context->setContextProperty(u"neighbour"_s, &neighbour);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/radio/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    QObject::connect(&single, &Single::asked, radio.get(), [&](const QUrl &url) { Q_EMIT radio->wanted(kindOf(url)); });
    if (const QString kind = kindOf(first); !kind.isEmpty())
        Q_EMIT radio->wanted(kind);
    QObject::connect(radio.get(), &Radio::done, &app, &QGuiApplication::quit);
    stopped = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(stopped, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, stopNow);
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    const int how = app.exec();
    single.leave();
    qDeleteAll(engine.rootObjects()); // The screens go before what they show.
    radio->deck()->stop(); // Before the shared folder that it plays from is let go.
    // A drive that stopped answering can hold a thread for minutes. All that matters is written down.
    if (!library->leave())
        std::_Exit(how);
    return how;
}
#include "main.moc"
