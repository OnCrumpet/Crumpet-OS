// crumpet-emergency: the page for emergency calls. It opens from the lock screen and lies over it, so nothing here
// may lead anywhere else: no other app, no file, no field that takes more than digits.
#include "../../../home/setup/src/setup.h"
#include "../../../home/src/pictures.h"
#include "../../../home/weather/src/looks.h"
#include "../../src/cutout.h"
#include "help.h"
#include "qwayland-kde-lockscreen-overlay-v1.h"
#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QScreen>
#include <QWaylandClientExtension>
#include <QWindow>

using namespace Qt::StringLiterals;

class OverTheLock : public QWaylandClientExtensionTemplate<OverTheLock>, public QtWayland::kde_lockscreen_overlay_v1
{
    Q_OBJECT
public:
    OverTheLock() : QWaylandClientExtensionTemplate(1) { initialize(); }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-emergency"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.emergency"_s);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/, setup/, words/ and emergency/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    const QCommandLineOption with(u"with"_s, u"What calls."_s, u"program"_s, QStringLiteral(LIB_DIR "/emergency-call"));
    line.addOptions({from, with});
    line.addHelpOption();
    line.process(app);
    const QString share = line.value(from);

    Setup place(share + u"/setup"_s, {share + u"/emergency/words"_s});
    // Read from the file and not asked of a service, as elsewhere: nothing here waits for anything.
    QString language = qEnvironmentVariable("LANG");
    if (QFile file(u"/etc/locale.conf"_s); file.open(QIODevice::ReadOnly))
        for (const QByteArray &one : file.readAll().split('\n'))
            if (one.startsWith("LANG="))
                language = QString::fromUtf8(one.mid(5)).remove(u'"');
    const QLocale chosen(language.section(u'.', 0, 0));
    place.setLanguage(chosen.language() == QLocale::C ? u"en"_s : QLocale::languageToCode(chosen.language()));
    Looks looks;
    Help help(line.value(with));
    Cutout cutout;
    // Which way round the phone is, this page does not know. It makes room while the phone is upright.
    if (const QScreen *screen = app.primaryScreen())
        cutout.follow(screen);

    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    auto *context = engine.rootContext();
    context->setContextProperty(u"place"_s, &place);
    context->setContextProperty(u"device"_s, &looks);
    context->setContextProperty(u"help"_s, &help);
    context->setContextProperty(u"cutout"_s, &cutout);
    engine.load(QUrl::fromLocalFile(share + u"/emergency/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
    OverTheLock lock;
    window->showFullScreen();
    // KWin has to know the window already, and not have a picture of it yet. Before showFullScreen() it ignores this
    // without a word, and the first picture is drawn once app.exec() runs.
    if (auto *surface = app.platformName().startsWith("wayland"_L1) ? reinterpret_cast<wl_surface *>(window->winId()) : nullptr; lock.isActive() && surface)
        lock.allow(surface);
    else
        qWarning("This can't be shown over the lock screen");
    return app.exec();
}
#include "main.moc"
