// crumpet-backup: keeps a copy of what belongs to the person on a drive, and puts it back.
// Without a command it shows its pages, with one it does what engine says. See ../README.md.
#include "../../photos/src/words.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "engine.h"
#include "looks.h"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <cstring>
#include <unistd.h>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    const QString share = QStringLiteral(SHARE_DIR);
    const bool toPutBack = argc == 2 && !std::strcmp(argv[1], "--put-back");
    if (argc > 1 && !toPutBack) {
        execv(ENGINE, argv);
        std::perror(ENGINE);
        return 1;
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-backup"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.backup"_s);

    const Words words(share + u"/backup/words"_s);
    Looks looks;
    Pads pads(false);
    Engine backup(QStringLiteral(ENGINE));
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    auto *context = engine.rootContext();
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"backup"_s, &backup);
    context->setContextProperty(u"toPutBack"_s, toPutBack);
    QJSEngine::setObjectOwnership(&backup, QJSEngine::CppOwnership);
    engine.load(QUrl::fromLocalFile(share + u"/backup/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    return app.exec();
}
