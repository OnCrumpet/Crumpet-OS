// crumpet-files: a person's own files on a TV, with a remote. See ../README.md.
#include "../../photos/src/looks.h"
#include "../../photos/src/pictures.h"
#include "../../photos/src/single.h"
#include "../../photos/src/words.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "folder.h"
#include "network.h"
#include "opener.h"
#include "places.h"
#include "work.h"
#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSocketNotifier>
#include <csignal>
#include <sys/eventfd.h>

using namespace Qt::StringLiterals;

// Being told to stop also has to end a copy properly, which cannot be done inside a signal.
static int told = -1;
static void tell(int)
{
    eventfd_write(told, 1);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-files"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.files"_s);

    QCommandLineParser line;
    line.addPositionalArgument(u"folder"_s, u"A folder to show, or a file to show in its folder."_s);
    const QCommandLineOption from(u"from"_s, u"The folder with ui/ and files/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);
    const QStringList asked = line.positionalArguments();
    const QUrl first = asked.isEmpty() ? QUrl() : QUrl::fromUserInput(asked.first(), QDir::currentPath(), QUrl::AssumeLocalFile);

    // One is enough, and two could work on the same files.
    Single single(u"files"_s);
    if (single.handOver(first))
        return 0;

    const Words words(line.value(from) + u"/files/words"_s);
    Looks looks;
    Pads pads(false);
    Network network;
    Folder::use(&network);
    Work work(&network);
    Places places(&network);
    Opener opener(&network);
    QObject::connect(&network, &Network::forgotten, &opener, &Opener::letGo);
    qmlRegisterType<Folder>("Crumpet.Files", 1, 0, "Folder");
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, line.value(from) + u"/ui"_s);
    photo::provideTo(&engine);
    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"network"_s, &network);
    context->setContextProperty(u"work"_s, &work);
    context->setContextProperty(u"places"_s, &places);
    context->setContextProperty(u"opener"_s, &opener);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/files/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    const auto show = [window](const QUrl &url) {
        if (const QFileInfo item(url.toLocalFile()); url.isLocalFile() && item.exists())
            QMetaObject::invokeMethod(window, "showItem", Q_ARG(QVariant, item.isDir() ? item.absoluteFilePath() : item.absolutePath()), Q_ARG(QVariant, item.isDir() ? QString() : item.absoluteFilePath()));
    };
    show(first);
    QObject::connect(&single, &Single::asked, window, [&](const QUrl &url) {
        show(url);
        window->requestActivate();
    });
    told = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(told, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, tell);
    return app.exec();
}
