// crumpet-setup: what a new device asks once, before its home screen or desktop starts for the
// first time. crumpet-setup.service starts it in a KWin of its own, on every edition.
#include "../../src/bluetooth.h"
#include "../../src/network.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "looks.h"
#include "setup.h"
#include "things.h"
#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-setup"_s);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"Take the interface from this folder, which has setup/ and ui/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);
    const QString folder = line.value(from);

    Setup setup(folder + u"/setup"_s);
    Looks looks(setup.property("edition").toString());
    Network network;
    Bluetooth bluetooth;
    Things things;
    Pads pads;
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, folder + u"/ui"_s);
    engine.rootContext()->setContextProperty(u"setup"_s, &setup);
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"network"_s, &network);
    engine.rootContext()->setContextProperty(u"bluetooth"_s, &bluetooth);
    engine.rootContext()->setContextProperty(u"things"_s, &things);
    QObject::connect(&setup, &Setup::spoken, &engine, &QQmlEngine::retranslate);
    engine.load(QUrl::fromLocalFile(folder + u"/setup/Setup.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    // `start` gives up on a setup that never gets as far as showing something.
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(window, &QQuickWindow::frameSwapped, &app, [] {
        QFile shown(qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/crumpet-setup-shown"_s);
        if (!shown.open(QIODevice::WriteOnly))
            qWarning() << "Could not say that it is on the screen:" << shown.errorString();
    }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    // The last page, for `keep` to show until the home screen is there.
    QObject::connect(&app, &QCoreApplication::aboutToQuit, window, [window] {
        const QString folder = qEnvironmentVariable("RUNTIME_DIRECTORY");
        // Hardly compressed: that would take longer than it saves.
        if (!folder.isEmpty() && window->property("page").toString() == "leaving"_L1
            && !window->grabWindow().save(folder + u"/leaving.png"_s, "PNG", 90))
            qWarning() << "Could not keep the last page in" << folder;
    });
    return app.exec();
}
