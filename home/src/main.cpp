// crumpet-home: the home screen of Crumpet OS on a TV. The parts here know the device; how it
// looks and what a key does is in ui/, in files that people can change.
#include "agent.h"
#include "aloud.h"
#include "ask.h"
#include "apps.h"
#include "batteries.h"
#include "before.h"
#include "bedtime.h"
#include "bluetooth.h"
#include "clicks.h"
#include "corner.h"
#include "device.h"
#include "door.h"
#include "family.h"
#include "keys.h"
#include "listen.h"
#include "magnifier.h"
#include "music.h"
#include "network.h"
#include "night.h"
#include "notices.h"
#include "ownfiles.h"
#include "pads.h"
#include "pointer.h"
#include "pin.h"
#include "pictures.h"
#include "playing.h"
#include "progress.h"
#include "sharper.h"
#include "casting.h"
#include "sound.h"
#include "tv.h"
#include "saves.h"
#include "windows.h"
#include "../setup/src/setup.h"
#include "../weather/src/clock.h"
#include <utility>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QProcess>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QWindow>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    // An app that starts must not find out how this program draws.
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-home"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.home"_s);
    app.setQuitOnLastWindowClosed(false);
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == "hicolor"_L1)
        QIcon::setThemeName(u"breeze-dark"_s);

    QCommandLineParser line;
    const QCommandLineOption asShipped(u"as-shipped"_s, u"Leave out the person's own changes to the interface."_s);
    const QCommandLineOption from(u"ui"_s, u"Take the interface from this folder."_s, u"folder"_s, QStringLiteral(UI_DIR));
    line.addOptions({asShipped, from});
    line.addHelpOption();
    line.process(app);
    const QString ui = line.value(from);
    const QString theirs = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-home/ui"_s;

    Device device;
    // What the first setup asked for can be changed in the settings.
    const QString share = QFileInfo(QStringLiteral(UI_DIR)).path();
    Setup place(share + u"/setup"_s, {share + u"/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    device.speakAgain();
    QObject::connect(&place, &Setup::changed, &device, [&] {
        QLocale::setDefault(place.locale());
        device.speakAgain();
    });
    QObject::connect(&place, &Setup::couldNot, &device, &Device::couldNot);
    // For this program's next start and for apps started from now on. Those that are open keep theirs.
    QObject::connect(&place, &Setup::localeSaved, &app, [](const QString &locale) {
        qputenv("LANG", locale.toUtf8());
        QProcess::startDetached(u"dbus-update-activation-environment"_s, {u"--systemd"_s, u"LANG"_s});
    });
    // The size that was chosen here, for apps started from now on: Qt's, GTK's and Crumpet's own.
    // Only through this program, or it would also reach Plasma when someone changes to that.
    const auto passSize = [&device] {
        const QByteArray size = QByteArray::number(device.size(), 'f', 1);
        for (const char *name : {"CRUMPET_SIZE", "QT_SCALE_FACTOR", "GDK_DPI_SCALE"})
            device.size() == 1 ? qunsetenv(name) : qputenv(name, size);
    };
    QObject::connect(&device, &Device::looksChanged, &app, passSize);
    passSize();
    Apps apps(true);
    QObject::connect(&place, &Setup::localeSaved, &apps, &Apps::readAgain, Qt::QueuedConnection);
    Windows windows(&apps);
    Keys keys;
    Pads pads;
    pads.remember();
    Pointer pointer(&keys);
    Sound sound;
    Network network;
    Bluetooth bluetooth;
    Tv tv;
    Notices notices;
    Agent agent;
    Playing playing;
    QObject::connect(&windows, &Windows::changed, &playing, [&, before = QString()] () mutable {
        const QString front = windows.atHome() ? QString() : windows.front();
        if (std::exchange(before, front) != front)
            playing.setFront(front.isEmpty() ? Whose() : windows.whose(front));
    });
    Progress progress;
    Batteries batteries;
    Clicks clicks(share + u"/clicks"_s);
    Sharper sharper;
    Casting casting(Casting::AtOnce);
    Aloud aloud;
    Ask asker(share + u"/ask"_s, QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-browser"_s);
    Listen listen;
    const auto speak = [&] {
        aloud.setProperty("language", place.property("language"));
        asker.setLanguage(place.property("language").toString());
        listen.setLanguage(place.property("language").toString());
    };
    QObject::connect(&place, &Setup::changed, &aloud, speak);
    speak();
    Family family;
    Door door([&family] { return family.who() == "grown"_L1; });
    Clock bells(false);
    Corner corner(&windows, &apps, &playing, [&family] { return family.who() == "grown"_L1; });
    Pin systemPin(Pin::System);
    Before before;
    // Held here and not in the interface, which people may have changed.
    QString last = u"not known yet"_s;
    const auto hold = [&] {
        const QVariantMap child = family.child().toMap();
        const bool grown = family.who() == "grown"_L1;
        // A child's time is counted for what is in front, and a grown-up's film is not theirs. Main.qml ends it
        // sooner, when the remote is handed over, and says when a grown-up is back.
        // Not each time their minutes are counted: what a child opens is to be heard.
        const bool other = family.who() != last;
        last = family.who();
        if (other && !grown)
            corner.end();
        const QStringList may = child.value(u"apps"_s).toStringList();
        apps.hold(!grown, may, child.value(u"id"_s).toString(), family.lent());
        // While nobody has said who they are, what the grown-ups left open stays open, covered.
        windows.hold(family.who(), !child.isEmpty(), family.lent() ? may + QStringList{decide::casting} : may);
        // Main.qml may have said it before this ended. Only now are the grown-ups' windows held back.
        if (const QVariant left = child.value(u"left"_s); other && !child.isEmpty() && (left.isNull() || left.toInt() > 0))
            corner.back();
    };
    QObject::connect(&family, &Family::changed, &apps, hold);
    QObject::connect(&family, &Family::changed, &apps, [&, tidied = false]() mutable {
        if (tidied || family.who() != "grown"_L1 || family.children().isEmpty())
            return;
        tidied = true;
        QStringList children;
        for (const QVariant &child : family.children())
            children << child.toMap().value(u"id"_s).toString();
        saves::tidy(children);
    });
    hold();
    // The person's own file, where there is one.
    Music music(QFileInfo(theirs).path() + u"/music/home.ogg"_s, share + u"/music"_s);
    QObject::connect(&pads, &Pads::homeButton, &keys, &Keys::homeButton);
    QObject::connect(&pads, &Pads::homeButtonGone, &keys, &Keys::homeButtonGone);
    // After what was already sent of its keys.
    QObject::connect(&pads, &Pads::unplugged, &pointer, &Pointer::letGo, Qt::QueuedConnection);
    QObject::connect(&keys, &Keys::pressed, &pads, [&pads](Qt::Key key, bool down) { pads.send(key, down); });
    QObject::connect(&keys, &Keys::taken, &pads, &Pads::setMenu);
    QObject::connect(&keys, &Keys::typed, &pads, &Pads::putDown);
    QObject::connect(&keys, &Keys::volume, &sound, &Sound::step);
    QObject::connect(&keys, &Keys::mute, &sound, &Sound::mute);

    QObject::connect(&tv, &Tv::home, &keys, &Keys::askHome);
    QObject::connect(&tv, &Tv::menu, &keys, &Keys::askMenu);
    QObject::connect(&tv, &Tv::turnedOff, &device, [&](bool shown) {
        if (shown) {
            corner.rest();
            sound.pauseAll();
        }
        if (tv.follows())
            device.sleep();
    });

    Magnifier magnifier;
    Night night(u"/usr/lib/crumpet-home/evener.so"_s);
    QObject::connect(&sound, &Sound::changed, &night, [&, worked = sound.works()] () mutable {
        if (!std::exchange(worked, sound.works()) && worked)
            night.soundIsBack();
    });
    Bedtime bedtime(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + u"/crumpet-home-bedtime"_s);
    QObject::connect(&tv, &Tv::slept, &bedtime, [&bedtime] { bedtime.set(0); }); // Somebody was faster.
    QObject::connect(&bedtime, &Bedtime::over, &device, [&] {
        // Or the film would go on in the morning, before anybody looks.
        corner.rest();
        sound.pauseAll();
        device.endTheDay();
    });

    const auto load = [&](bool own) {
        auto *engine = new QQmlApplicationEngine(&app);
        const QString files = own ? withOwnFiles(ui, theirs) : ui;
        Pictures::provideTo(engine, files);
        auto *context = engine->rootContext();
        context->setContextProperty(u"agent"_s, &agent);
        context->setContextProperty(u"systemPin"_s, &systemPin);
        context->setContextProperty(u"oldSystem"_s, &before);
        context->setContextProperty(u"place"_s, &place);
        QObject::connect(&place, &Setup::spoken, engine, &QQmlEngine::retranslate);
        context->setContextProperty(u"apps"_s, &apps);
        context->setContextProperty(u"windows"_s, &windows);
        context->setContextProperty(u"keys"_s, &keys);
        context->setContextProperty(u"sound"_s, &sound);
        context->setContextProperty(u"network"_s, &network);
        context->setContextProperty(u"bluetooth"_s, &bluetooth);
        context->setContextProperty(u"tv"_s, &tv);
        context->setContextProperty(u"device"_s, &device);
        context->setContextProperty(u"family"_s, &family);
        context->setContextProperty(u"bells"_s, &bells);
        context->setContextProperty(u"notices"_s, &notices);
        context->setContextProperty(u"pads"_s, &pads);
        context->setContextProperty(u"pointer"_s, &pointer);
        context->setContextProperty(u"playing"_s, &playing);
        context->setContextProperty(u"progress"_s, &progress);
        context->setContextProperty(u"batteries"_s, &batteries);
        context->setContextProperty(u"clicks"_s, &clicks);
        context->setContextProperty(u"music"_s, &music);
        context->setContextProperty(u"sharper"_s, &sharper);
        context->setContextProperty(u"casting"_s, &casting);
        context->setContextProperty(u"aloud"_s, &aloud);
        context->setContextProperty(u"door"_s, &door);
        context->setContextProperty(u"asker"_s, &asker);
        context->setContextProperty(u"listen"_s, &listen);
        context->setContextProperty(u"corner"_s, &corner);
        context->setContextProperty(u"magnifier"_s, &magnifier);
        context->setContextProperty(u"night"_s, &night);
        context->setContextProperty(u"bedtime"_s, &bedtime);
        engine->load(QUrl::fromLocalFile(files + u"/Main.qml"_s));
        return engine;
    };
    const bool changes = !line.isSet(asShipped) && QFile::exists(theirs);
    auto *engine = load(changes);
    if (changes && engine->rootObjects().isEmpty()) {
        delete engine;
        engine = load(false);
        notices.Notify({}, 0, u"dialog-warning"_s, Device::tr("Your changes to the home screen were left out"),
                       Device::tr("One of the files in %1 does not work.").arg(theirs), {}, {}, 0);
    }
    if (engine->rootObjects().isEmpty())
        return 1;
    auto *home = qobject_cast<QWindow *>(engine->rootObjects().constFirst());
    windows.setHome(home);
    keys.watch(home);
    // The first picture of the home screen is there: KWin takes its usual arrow. See session/crumpet-tv-session.
    QObject::connect(qobject_cast<QQuickWindow *>(home), &QQuickWindow::frameSwapped, &app, [] {
        auto change = QDBusMessage::createSignal(u"/KGlobalSettings"_s, u"org.kde.KGlobalSettings"_s, u"notifyChange"_s);
        change << 5 << 0; // the arrow, as Plasma's settings say it
        QDBusConnection::sessionBus().send(change);
    }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    door.open();
    corner.open();
    return app.exec();
}
