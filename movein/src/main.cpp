// crumpet-movein: brings someone's photos, files and contacts from the device they had before. That one
// opens a page in its browser, over the network at home. See ../README.md.
#include "../../home/src/pictures.h"
#include "../../remote/src/picture.h"
#include "../../remote/src/seal.h"
#include "../../remote/src/words.h"
#include "door.h"
#include "keeper.h"
#include "looks.h"
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QSocketNotifier>
#include <QUrl>
#include <csignal>
#include <sys/eventfd.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString ownName = u"io.github.oncrumpet.movein"_s;

/// What another start of this program asks the one that runs.
class Again : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.movein")
public Q_SLOTS:
    /// `token` is what KWin gave the program that a person started: it may come to the front.
    Q_SCRIPTABLE void Show(const QString &token)
    {
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        Q_EMIT show();
    }
Q_SIGNALS:
    void show();
};

/// Other apps that can take it from here. Empty where one is missing.
class Others : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool backup MEMBER m_backup CONSTANT)
    Q_PROPERTY(bool photos MEMBER m_photos CONSTANT)
public:
    /// What was kept of another device with Crumpet OS.
    Q_INVOKABLE void openBackup() { start(u"crumpet-backup"_s, {u"--put-back"_s}); }
    Q_INVOKABLE void openPhotos() { start(u"crumpet-photos"_s, {}); }

private:
    static bool has(const QString &program) { return !QStandardPaths::findExecutable(program).isEmpty(); }
    static void start(const QString &program, const QStringList &with)
    {
        // Started as the session starts apps, so that it does not end together with this program.
        QProcess::startDetached(u"systemd-run"_s, QStringList{u"--user"_s, u"--quiet"_s, u"--collect"_s, u"--slice=app.slice"_s, program} + with);
    }
    const bool m_backup = has(u"crumpet-backup"_s), m_photos = has(u"crumpet-photos"_s);
};

/// The session ends. What is half here is taken away first, and that can't be done in a signal.
static int ending = -1;
static void end(int)
{
    const quint64 one = 1;
    [[maybe_unused]] const auto written = ::write(ending, &one, sizeof one);
}

int main(int argc, char **argv)
{
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); // Qt takes it away.
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-movein"_s);
    app.setDesktopFileName(ownName);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"The folder with ui/ and movein/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    const QCommandLineOption only(u"only"_s, u"Listen on this address alone, to try a change."_s, u"address"_s);
    line.addOptions({from, only});
    line.addHelpOption();
    line.process(app);

    QDBusConnection bus = QDBusConnection::sessionBus();
    Again again;
    bus.registerObject(u"/"_s, &again, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(ownName) && bus.isConnected()) {
        bus.call(QDBusMessage::createMethodCall(ownName, u"/"_s, ownName, u"Show"_s) << token);
        return 0;
    }
    if (!Seal::begin())
        qFatal("There is nothing here to make keys with");
    // Only now, as another one that runs has files of its own there.
    Keeper::tidy();

    // Or Arabic words among others are drawn in a hand that is made for Urdu.
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s);
    const QString share = QDir(line.value(from)).absolutePath(), data = share + u"/movein"_s;
    Words words(data + u"/words"_s);
    words.speak(QLocale().name());

    Looks looks;
    Others others;
    Door door(data + u"/page"_s, data + u"/words"_s);
    if (line.isSet(only))
        door.useOnly(QHostAddress(line.value(only)));

    qmlRegisterType<Picture>("Crumpet.Movein", 1, 0, "Picture");
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, share + u"/ui"_s);
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"door"_s, &door);
    engine.rootContext()->setContextProperty(u"others"_s, &others);
    engine.load(QUrl::fromLocalFile(data + u"/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    // The code works only while someone can see it. On a desk that is also beside another window.
    const auto seen = [&] { door.setShowing(window->isVisible() && (window->isActive() || looks.property("edition") == u"desk"_s)); };
    QObject::connect(window, &QWindow::activeChanged, &door, seen);
    QObject::connect(window, &QWindow::visibleChanged, &door, seen);
    seen();
    QObject::connect(&again, &Again::show, window, [window] {
        window->show();
        window->raise();
        window->requestActivate();
    });
    QObject::connect(&engine, &QQmlApplicationEngine::quit, &app, &QGuiApplication::quit);
    ending = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    QSocketNotifier stop(ending, QSocketNotifier::Read);
    QObject::connect(&stop, &QSocketNotifier::activated, &app, &QGuiApplication::quit);
    std::signal(SIGTERM, end);
    return app.exec();
}

#include "main.moc"
