// crumpet-setup: what a new device asks once, before its home screen or desktop starts for the
// first time. crumpet-setup.service starts it in a KWin of its own, on every edition.
#include "../../src/aloud.h"
#include "../../src/bluetooth.h"
#include "../../src/casting.h"
#include "../../src/network.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#ifdef WITH_SOUND
#include "../../src/sound.h"
#include "trial.h"
#endif
#include "leaving.h"
#include "looks.h"
#include "setup.h"
#include "things.h"
#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTimer>
#include <csignal>
#include <unistd.h>

using namespace Qt::StringLiterals;

/// A key that nobody here made up came from a remote or a keyboard, so the words are a remote's again.
class Typed : public QObject
{
public:
    explicit Typed(Pads *pads) : m_pads(pads) {}
    bool eventFilter(QObject *, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress && event->spontaneous())
            m_pads->putDown();
        return false;
    }

private:
    Pads *m_pads;
};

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
    Casting casting(Casting::WithTheSession);
    Pads pads;
    pads.remember();
    Typed typed(&pads);
    app.installEventFilter(&typed);
    Aloud aloud;
    const auto speak = [&] { aloud.setLanguage(setup.property("language").toString()); };
    QObject::connect(&setup, &Setup::changed, &aloud, speak);
    speak();
    QObject::connect(&aloud, &Aloud::changed, &looks, [&] { looks.readAloud(aloud.on()); });
    if (setup.takeUp(u"/var/lib/crumpet-os/from-installer"_s))
        aloud.setOn(true);
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, folder + u"/ui"_s);
    engine.rootContext()->setContextProperty(u"setup"_s, &setup);
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"network"_s, &network);
    engine.rootContext()->setContextProperty(u"bluetooth"_s, &bluetooth);
    engine.rootContext()->setContextProperty(u"things"_s, &things);
    engine.rootContext()->setContextProperty(u"pads"_s, &pads);
    engine.rootContext()->setContextProperty(u"casting"_s, &casting);
    engine.rootContext()->setContextProperty(u"aloud"_s, &aloud);
    // A name without anything behind it, where the setup does not ask about the sound.
    QObject *speakers = nullptr, *trialSound = nullptr;
#ifdef WITH_SOUND
    Sound sound;
    Trial trial;
    speakers = &sound;
    trialSound = &trial;
    // What an output is called is a text as well.
    QObject::connect(&setup, &Setup::spoken, &sound, &Sound::changed);
#endif
    engine.rootContext()->setContextProperty(u"speakers"_s, speakers);
    engine.rootContext()->setContextProperty(u"trialSound"_s, trialSound);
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
    // The last page, for `keep` and `cover` to show until the home screen is there.
    QObject::connect(&setup, &Setup::finishing, window, [window] {
        const QString folder = qEnvironmentVariable("RUNTIME_DIRECTORY");
        if (!folder.isEmpty() && !leaving::save(window->grabWindow(), folder + u"/leaving"_s))
            qWarning() << "Could not keep the last page in" << folder;
        // KWin ends first and this with it. The other way round it would draw a black screen between.
        QFile name(u"/proc/%1/comm"_s.arg(getppid()));
        if (name.open(QIODevice::ReadOnly) && name.readAll().trimmed() == "kwin_wayland" && kill(getppid(), SIGTERM) == 0)
            QTimer::singleShot(5000, qApp, &QCoreApplication::quit);
        else
            QCoreApplication::quit();
    });
    return app.exec();
}
