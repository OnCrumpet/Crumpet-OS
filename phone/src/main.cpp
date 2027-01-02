// crumpet-phone: the home screen of Crumpet OS on a phone. What knows the device is shared with
// the TV, in home/src. How it looks and what a finger does is in ui/, which people can change.
#include "../../home/src/agent.h"
#include "../../home/src/apps.h"
#include "../../home/src/bluetooth.h"
#include "../../home/src/device.h"
#include "../../home/src/keys.h"
#include "../../home/src/network.h"
#include "../../home/src/notices.h"
#include "../../home/src/ownfiles.h"
#include "../../home/src/pictures.h"
#include "../../home/src/pin.h"
#include "startcode.h"
#include "../../home/src/sound.h"
#include "../../home/src/turning.h"
#include "../../home/src/windows.h"
#include "../../home/setup/src/setup.h"
#include "../../home/weather/src/clock.h"
#include "battery.h"
#include "cutout.h"
#include "lights.h"
#include "power.h"
#include "touch.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QScreen>
#include <QStandardPaths>
#include <QWindow>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    // The same name as on a TV, so that the same settings are found.
    app.setApplicationName(u"crumpet-home"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.phone"_s);
    app.setQuitOnLastWindowClosed(false);
    if (QIcon::themeName().isEmpty() || QIcon::themeName() == "hicolor"_L1)
        QIcon::setThemeName(u"breeze-dark"_s);

    QCommandLineParser line;
    const QCommandLineOption asShipped(u"as-shipped"_s, u"Leave out the person's own changes to the interface."_s);
    const QCommandLineOption from(u"from"_s, u"Take the interface from this folder, which has phone/ and ui/ in it."_s, u"folder"_s, QStringLiteral(UI_DIR));
    const QCommandLineOption shape(u"screen"_s, u"What is cut out of the screen, instead of what is known of this phone."_s, u"file"_s);
    line.addOptions({asShipped, from, shape});
    line.addHelpOption();
    line.process(app);
    const QString ours = line.value(from);
    const QString theirs = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/crumpet-home"_s;

    Device device;
    // As on the TV: what the first setup asked for can be changed in the settings.
    const QString share = QStringLiteral(UI_DIR);
    Setup place(share + u"/setup"_s, {share + u"/words"_s, share + u"/phone/words"_s});
    place.readDevice();
    QLocale::setDefault(place.locale());
    device.speakAgain();
    QObject::connect(&place, &Setup::changed, &device, [&] {
        QLocale::setDefault(place.locale());
        device.speakAgain();
    });
    QObject::connect(&place, &Setup::couldNot, &device, &Device::couldNot);
    // For apps started from now on. Those that are open keep theirs.
    QObject::connect(&place, &Setup::localeSaved, &app, [](const QString &locale) {
        qputenv("LANG", locale.toUtf8());
        QProcess::startDetached(u"dbus-update-activation-environment"_s, {u"--systemd"_s, u"LANG"_s});
    });
    if (qgetenv("TZ").isEmpty())
        qputenv("TZ", device.zone().toUtf8());
    Cutout cutout(line.isSet(shape) ? line.value(shape) : Cutout::file(line.isSet(asShipped) ? QString() : Cutout::ownFile()));
    // A card in the switcher is the whole app, sharp enough to start out as large as the screen.
    const auto cards = [&device, &cutout](const QRect &screen) {
        // The bar and the strip, which is 22 of the units in Size.qml, are not the app's.
        QSize whole = screen.size();
        const double unit = device.size() * qMin(whole.width(), whole.height()) / 390.0;
        whole.rheight() -= cutout.bar(unit) + qRound(22 * unit);
        const bool wide = whole.width() > whole.height();
        const QSize size = whole.scaled(wide ? 1600 : 720, wide ? 720 : 1600, Qt::KeepAspectRatio);
        Pictures::cardSize(size, qMin(size.width(), size.height()) / 18);
    };
    if (const QScreen *screen = app.primaryScreen()) {
        cutout.follow(screen); // First, as the cards ask it.
        cards(screen->geometry());
        QObject::connect(screen, &QScreen::geometryChanged, &app, cards);
        // That the phone was turned is heard apart from its new size, maybe later.
        QObject::connect(&cutout, &Cutout::changed, screen, [screen, cards] { cards(screen->geometry()); });
    }
    Apps apps;
    QObject::connect(&place, &Setup::localeSaved, &apps, &Apps::readAgain, Qt::QueuedConnection);
    Windows windows(&apps, 700);
    Keys keys;
    Sound sound;
    Network network;
    Bluetooth bluetooth;
    Notices notices(true);
    Battery battery;
    Lights lights;
    Pin pin(Pin::LockScreen), systemPin(Pin::System);
    StartCode startCode;
    Agent agent;
    Power power;
    Touch touch;
    Turning turning(Turning::When::Always);
    QObject::connect(&turning, &Turning::changed, &cutout, [&] { cutout.setTurned(turning.turned()); });
    // Of what it knows only the weather is shown here: KDE's clock has the timers and alarms.
    Clock bells(false);
    QObject::connect(&keys, &Keys::volume, &sound, &Sound::step);
    QObject::connect(&keys, &Keys::mute, &sound, &Sound::mute);

    const auto load = [&](bool own) {
        auto *engine = new QQmlApplicationEngine(&app);
        const QString files = own ? withOwnFiles(ours, theirs) : ours;
        Pictures::provideTo(engine, files + u"/phone"_s);
        const std::initializer_list<std::pair<const char *, QObject *>> known = {
            {"apps", &apps}, {"windows", &windows}, {"keys", &keys}, {"sound", &sound}, {"network", &network}, {"bluetooth", &bluetooth}, {"device", &device},
            {"notices", &notices}, {"battery", &battery}, {"lights", &lights}, {"power", &power}, {"pin", &pin}, {"systemPin", &systemPin}, {"startCode", &startCode}, {"agent", &agent}, {"touch", &touch}, {"turning", &turning}, {"cutout", &cutout}, {"place", &place}, {"bells", &bells}};
        for (const auto &[name, object] : known)
            engine->rootContext()->setContextProperty(QLatin1String(name), object);
        QObject::connect(&place, &Setup::spoken, engine, &QQmlEngine::retranslate);
        engine->load(QUrl::fromLocalFile(files + u"/phone/Main.qml"_s));
        return engine;
    };
    const bool changes = !line.isSet(asShipped) && (QFile::exists(theirs + u"/phone"_s) || QFile::exists(theirs + u"/ui"_s));
    auto *engine = load(changes);
    if (changes && engine->rootObjects().isEmpty()) {
        delete engine;
        engine = load(false);
        notices.Notify({}, 0, u"dialog-warning"_s, QObject::tr("Your changes to the home screen were left out"),
                       QObject::tr("One of the files in %1 does not work.").arg(theirs), {}, {}, 0);
    }
    if (engine->rootObjects().isEmpty())
        return 1;
    auto *home = qobject_cast<QWindow *>(engine->rootObjects().constFirst());
    windows.setHome(home);
    keys.watch(home);
    return app.exec();
}
