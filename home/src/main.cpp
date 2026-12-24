// crumpet-home: the home screen of Crumpet OS on a TV. The parts here know the device; how it
// looks and what a key does is in ui/, in files that people can change.
#include "apps.h"
#include "bluetooth.h"
#include "device.h"
#include "keys.h"
#include "network.h"
#include "notices.h"
#include "pads.h"
#include "pictures.h"
#include "sound.h"
#include "tv.h"
#include "windows.h"
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlAbstractUrlInterceptor>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>
#include <QWindow>

using namespace Qt::StringLiterals;

/// A file with the same name in the person's own folder takes the place of ours.
class OwnFiles : public QObject, public QQmlAbstractUrlInterceptor
{
public:
    OwnFiles(const QString &ours, const QString &theirs) : m_ours(ours + u'/'), m_theirs(theirs + u'/') {}
    QUrl intercept(const QUrl &url, DataType) override
    {
        const QString path = url.toLocalFile();
        if (path.startsWith(m_ours))
            if (const QString own = m_theirs + path.mid(m_ours.size()); QFile::exists(own) && !own.endsWith(u"qmldir"_s))
                return QUrl::fromLocalFile(own);
        return url;
    }
private:
    QString m_ours, m_theirs;
};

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

    // The zone the person chose, for this program and what it starts.
    Device device;
    if (qgetenv("TZ").isEmpty())
        qputenv("TZ", device.zone().toUtf8());
    Apps apps;
    Windows windows(&apps);
    Keys keys;
    Pads pads;
    Sound sound;
    Network network;
    Bluetooth bluetooth;
    Tv tv;
    Notices notices;
    QObject::connect(&pads, &Pads::homeButton, &keys, &Keys::homeButton);
    QObject::connect(&pads, &Pads::homeButtonGone, &keys, &Keys::homeButtonGone);
    QObject::connect(&keys, &Keys::pressed, &pads, &Pads::send);
    QObject::connect(&keys, &Keys::taken, &pads, &Pads::setMenu);
    QObject::connect(&keys, &Keys::volume, &sound, &Sound::step);
    QObject::connect(&keys, &Keys::mute, &sound, &Sound::mute);

    QObject::connect(&tv, &Tv::home, &keys, &Keys::askHome);
    QObject::connect(&tv, &Tv::menu, &keys, &Keys::askMenu);
    QObject::connect(&tv, &Tv::turnedOff, &device, [&](bool shown) {
        if (shown)
            sound.pauseAll();
        if (tv.follows())
            device.sleep();
    });

    const auto load = [&](bool own) {
        auto *engine = new QQmlApplicationEngine(&app);
        Pictures::provideTo(engine, ui);
        if (own)
            engine->addUrlInterceptor(new OwnFiles(ui, theirs));
        auto *context = engine->rootContext();
        context->setContextProperty(u"apps"_s, &apps);
        context->setContextProperty(u"windows"_s, &windows);
        context->setContextProperty(u"keys"_s, &keys);
        context->setContextProperty(u"sound"_s, &sound);
        context->setContextProperty(u"network"_s, &network);
        context->setContextProperty(u"bluetooth"_s, &bluetooth);
        context->setContextProperty(u"tv"_s, &tv);
        context->setContextProperty(u"device"_s, &device);
        context->setContextProperty(u"notices"_s, &notices);
        engine->load(QUrl::fromLocalFile(ui + u"/Main.qml"_s));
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
    return app.exec();
}
