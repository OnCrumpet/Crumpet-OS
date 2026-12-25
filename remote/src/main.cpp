// crumpet-remote: a phone on the same network as remote, keyboard and mouse of this device, and
// to send it photos and files. There is no app to install and no server in between.
//
// Started from the home screen it shows the code to scan. Once a phone is paired, it also starts
// with the session, without a window, so that the phone works the next day too.
#include "arrivals.h"
#include "hands.h"
#include "phones.h"
#include "picture.h"
#include "seal.h"
#include "server.h"
#include "words.h"
#include <QCommandLineParser>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

static const QString ownName = u"io.github.oncrumpet.remote"_s;

/// What another start of this program asks the one that runs.
class Again : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.remote")
public Q_SLOTS:
    /// `token` is what KWin gave the program that a person started: it may come to the front.
    /// `lang` and `size` are the language and the size of text it was started with, which may have
    /// changed since this one was.
    Q_SCRIPTABLE void Show(const QString &token, const QString &lang, double size)
    {
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        Q_EMIT show(lang, size);
    }
Q_SIGNALS:
    void show(const QString &lang, double size);
};

static void tell(const QString &title, const QString &text)
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s);
    call << Server::tr("Phone as remote") << 0u << ownName << title << text << QStringList() << QVariantMap{{u"desktop-entry"_s, ownName}} << -1;
    QDBusConnection::sessionBus().asyncCall(call);
}

/// Puts an app that is already open in front of the others. It hears of a new file by itself, but KWin
/// lets a window come forward only on behalf of one that is being used, and the phone is no window.
static void bringForward(const QString &entry)
{
    const auto ask = [](const QString &what, const QVariantList &with) {
        auto call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, u"/WindowsRunner"_s, u"org.kde.krunner1"_s, what);
        call.setArguments(with);
        return QDBusConnection::sessionBus().asyncCall(call);
    };
    auto *found = new QDBusPendingCallWatcher(ask(u"Match"_s, {entry}), qApp);
    QObject::connect(found, &QDBusPendingCallWatcher::finished, qApp, [ask, found] {
        found->deleteLater();
        const QVariantList answer = found->reply().arguments();
        if (found->isError() || answer.isEmpty() || !answer.first().canConvert<QDBusArgument>())
            return;
        // Windows, each with what KWin calls it first. None is no fault: a new window comes to the front.
        const auto windows = answer.first().value<QDBusArgument>();
        if (windows.currentSignature() != "a(sssida{sv})"_L1)
            return;
        windows.beginArray();
        if (windows.atEnd())
            return;
        QString first;
        windows.beginStructure();
        windows >> first;
        ask(u"Run"_s, {first, QString()});
    });
}

int main(int argc, char **argv)
{
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); // Qt takes it away.
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-remote"_s);
    app.setDesktopFileName(ownName);
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser line;
    const QCommandLineOption quiet(u"background"_s, u"Without a window, for phones that were paired before."_s);
    const QCommandLineOption from(u"data"_s, u"Take the pages from this folder."_s, u"folder"_s, QStringLiteral(DATA_DIR));
    const QCommandLineOption only(u"only"_s, u"Listen on this address alone, to try a change."_s, u"address"_s);
    line.addOptions({quiet, from, only});
    line.addHelpOption();
    line.process(app);

    const QString lang = QLocale().name();
    // From the home screen's settings. Not there for the usual size.
    bool chosen = false;
    double size = qEnvironmentVariable("CRUMPET_SIZE").toDouble(&chosen);
    if (!chosen)
        size = 1;
    QDBusConnection bus = QDBusConnection::sessionBus();
    Again again;
    bus.registerObject(u"/"_s, &again, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(ownName)) {
        if (!line.isSet(quiet))
            bus.call(QDBusMessage::createMethodCall(ownName, u"/"_s, ownName, u"Show"_s) << token << lang << size);
        return 0;
    }
    if (!Seal::begin())
        qFatal("There is nothing here to make keys with");

    // Or Arabic words among others are drawn in a hand that is made for Urdu.
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s);
    Words words(line.value(from) + u"/words"_s);
    words.speak(lang);

    // Flatpak shows this folder to no other app, not even to one that may read all of the home folder.
    Phones phones(QDir::homePath() + u"/.var/app/"_s + ownName + u"/phones.json"_s);
    if (line.isSet(quiet) && phones.isEmpty())
        return 0;
    Arrivals::tidy();
    Hands hands;
    if (!hands.able())
        qWarning("KWin does not let this program press keys");
    Server server(line.value(from) + u"/page"_s, line.value(from) + u"/words"_s, &phones, &hands);
    if (line.isSet(only))
        server.useOnly(QHostAddress(line.value(only)));

    server.useViewer(QStandardPaths::findExecutable(u"crumpet-photos"_s));
    server.useBrowser(!QStandardPaths::findExecutable(u"crumpet-browser"_s).isEmpty());
    // Started as the session starts apps, so that they do not end together with this program, and the
    // home screen knows which app it is: a child may not have it.
    const auto start = [](const QString &entry, const QStringList &command) {
        QProcess::startDetached(u"systemd-run"_s, QStringList{u"--user"_s, u"--quiet"_s, u"--collect"_s, u"--expand-environment=no"_s, u"--slice=app.slice"_s,
            u"--unit=app-"_s + entry + u'@' + QString::fromLatin1(Seal::random(4).toHex()) + u".service"_s} + command);
        bringForward(entry);
    };
    QObject::connect(&server, &Server::show, &app, [start](const QString &place) { start(u"io.github.oncrumpet.photos"_s, {u"crumpet-photos"_s, place}); });
    QObject::connect(&server, &Server::open, &app, [start](const QString &link) { start(u"io.github.oncrumpet.browser"_s, {u"crumpet-browser"_s, link}); });

    qmlRegisterType<Picture>("Crumpet.Remote", 1, 0, "Picture");
    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    const auto show = [&] {
        if (!window) {
            engine.rootContext()->setContextProperty(u"phones"_s, &phones);
            engine.rootContext()->setContextProperty(u"server"_s, &server);
            engine.load(QUrl::fromLocalFile(QFileInfo(line.value(from) + u"/ui/Main.qml"_s).absoluteFilePath()));
            window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            if (!window)
                return app.exit(1);
            // The code works only while someone can see it.
            const auto seen = [&] { server.setShowing(window->isVisible() && window->isActive()); };
            QObject::connect(window, &QWindow::activeChanged, &server, seen);
            QObject::connect(window, &QWindow::visibleChanged, &server, [&, seen] {
                seen();
                if (!window->isVisible() && phones.isEmpty() && !phones.isUnsaved())
                    app.quit();
            });
        }
        window->setProperty("size", std::clamp(size, 0.8, 1.6));
        window->showFullScreen();
        window->raise();
        window->requestActivate();
    };
    QObject::connect(&again, &Again::show, &app, [&](const QString &lang, double chosen) {
        size = chosen;
        words.speak(lang);
        engine.retranslate();
        show();
    });
    QObject::connect(&phones, &Phones::changed, &app, [&] {
        if (phones.isEmpty() && !phones.isUnsaved() && !(window && window->isVisible()))
            app.quit();
    });
    QObject::connect(&server, &Server::taken, &app, [] {
        tell(Server::tr("Phones cannot connect"), Server::tr("Another program on this device is in the way. Do not open the remote on a phone until this device was restarted."));
    });
    QObject::connect(&server, &Server::paired, &app, [](const QString &name) {
        tell(Server::tr("%1 is paired").arg(name), Server::tr("It can now steer this device and send it files."));
    });
    QObject::connect(&server, &Server::brought, &app, [](const QString &name, int files, const QString &place) {
        const QString folder = QDir::home().relativeFilePath(QFileInfo(place).path());
        tell(files == 1 ? Server::tr("A file from %1").arg(name) : Server::tr("%1 files from %2").arg(files).arg(name),
             files == 1 ? Server::tr("%1 is in %2").arg(QFileInfo(place).fileName(), folder) : Server::tr("The last one is in %1").arg(folder));
    });
    if (!line.isSet(quiet))
        QMetaObject::invokeMethod(&app, show, Qt::QueuedConnection);
    return app.exec();
}

#include "main.moc"
