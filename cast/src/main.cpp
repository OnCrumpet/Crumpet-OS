// crumpet-cast: phones and computers on the same network show films, music, pictures and, from a
// computer, their screen on this TV. Whoever is at the TV says yes first.
//
// It listens while its page is open and while something is shown. If the person wants it, it also
// starts with the session and is always ready.
#include "door.h"
#include "guests.h"
#include "kids.h"
#include "player.h"
#include "stage.h"
#include "words.h"
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUuid>

using namespace Qt::StringLiterals;

static const QString ownName = u"io.github.oncrumpet.cast"_s;

/// What another start of this program asks the one that runs.
class Again : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.oncrumpet.cast")
public Q_SLOTS:
    /// `token` lets the window come to the front. `lang` may have changed since this one started.
    Q_SCRIPTABLE void Show(const QString &token, const QString &lang)
    {
        if (!token.isEmpty())
            qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
        Q_EMIT show(lang);
    }
Q_SIGNALS:
    void show(const QString &lang);
};

/// Whether it is ready all the time. The session looks at the same file (session/crumpet-cast.service).
class Always : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
public:
    explicit Always(const QString &folder) : m_file(folder + u"/always"_s) { }
    bool on() const { return QFile::exists(m_file); }
    void setOn(bool on)
    {
        if (on) {
            QDir().mkpath(QFileInfo(m_file).path());
            QFile file(m_file);
            if (!file.open(QFile::WriteOnly))
                qWarning("%s: %s", qPrintable(m_file), qPrintable(file.errorString()));
        } else {
            QFile::remove(m_file);
        }
        Q_EMIT changed();
    }
Q_SIGNALS:
    void changed();

private:
    const QString m_file;
};

static void tell(const QString &title, const QString &text)
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s);
    call << Stage::tr("Cast to this TV") << 0u << ownName << title << text << QStringList() << QVariantMap{{u"desktop-entry"_s, ownName}} << -1;
    QDBusConnection::sessionBus().asyncCall(call);
}

/// By which senders know this TV again. Made up once, and says nothing about the device.
static QString ownId(const QString &folder)
{
    QFile file(folder + u"/id"_s);
    if (file.open(QFile::ReadOnly))
        if (const QUuid id(QString::fromLatin1(file.readAll().trimmed())); !id.isNull())
            return id.toString(QUuid::WithoutBraces);
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QDir().mkpath(folder);
    if (QSaveFile fresh(file.fileName()); fresh.open(QFile::WriteOnly)) {
        fresh.write(id.toLatin1() + '\n');
        fresh.commit();
    }
    return id;
}

int main(int argc, char **argv)
{
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN"); // Qt takes it away.
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-cast"_s);
    app.setDesktopFileName(ownName);
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser line;
    const QCommandLineOption quiet(u"background"_s, u"Without a window, if the person wants it to be always ready."_s);
    const QCommandLineOption from(u"data"_s, u"Take the pages from this folder."_s, u"folder"_s, QStringLiteral(DATA_DIR));
    const QCommandLineOption only(u"only"_s, u"Listen on this address alone, to try a change."_s, u"address"_s);
    line.addOptions({quiet, from, only});
    line.addHelpOption();
    line.process(app);

    const QString lang = QLocale().name();
    QDBusConnection bus = QDBusConnection::sessionBus();
    Again again;
    bus.registerObject(u"/"_s, &again, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(ownName)) {
        if (!line.isSet(quiet))
            bus.call(QDBusMessage::createMethodCall(ownName, u"/"_s, ownName, u"Show"_s) << token << lang);
        return 0;
    }
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Arabic, u"Noto Sans Arabic"_s);
    Words words(line.value(from) + u"/words"_s);
    words.speak(lang);

    const QString folder = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/crumpet-cast"_s;
    Always always(folder);
    if (line.isSet(quiet) && !always.on())
        return 0;
    const QString host = QSysInfo::machineHostName();
    Kids kids(qEnvironmentVariable("CRUMPET_FAMILY_SOCKET", u"/run/crumpet-os-family"_s), u"/usr/lib/systemd/system/crumpet-os-family.socket"_s);
    Guests guests(&kids);
    Player player(QFileInfo(line.value(from) + u"/keys.conf"_s).absoluteFilePath(), QFileInfo(line.value(from) + u"/sound.conf"_s).absoluteFilePath());
    Stage stage(&guests, &player, &kids);
    Door door(&stage, host.isEmpty() ? u"TV"_s : host, ownId(folder));
    if (line.isSet(only))
        door.useOnly(QHostAddress(line.value(only)));

    QQmlApplicationEngine engine;
    QQuickWindow *window = nullptr;
    QTimer leaves;
    leaves.setSingleShot(true);
    leaves.setInterval(10000);
    QObject::connect(&leaves, &QTimer::timeout, &app, &QCoreApplication::quit);
    const auto settle = [&] {
        const bool wanted = always.on() || (window && window->isVisible()) || stage.busy();
        if (wanted)
            door.setOpen(true);
        // Between two pictures there is a moment with none.
        wanted ? leaves.stop() : leaves.start();
    };
    const auto show = [&] {
        if (!window) {
            for (const auto &[name, what] : {std::pair<QString, QObject *>{u"door"_s, &door}, {u"guests"_s, &guests}, {u"stage"_s, &stage}, {u"always"_s, &always}})
                engine.rootContext()->setContextProperty(name, what);
            engine.load(QUrl::fromLocalFile(QFileInfo(line.value(from) + u"/ui/Main.qml"_s).absoluteFilePath()));
            window = engine.rootObjects().isEmpty() ? nullptr : qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
            if (!window)
                return app.exit(1);
            QObject::connect(window, &QWindow::visibleChanged, &app, settle, Qt::QueuedConnection);
        }
        window->showMaximized();
        window->raise();
        window->requestActivate();
        settle();
    };
    QObject::connect(&again, &Again::show, &app, [&](const QString &lang) {
        words.speak(lang);
        engine.retranslate();
        show();
    });
    QObject::connect(&always, &Always::changed, &app, settle);
    QObject::connect(&stage, &Stage::changed, &app, settle, Qt::QueuedConnection);
    // The question is on the page. Over an app only a note says so: nobody on the network may
    // interrupt what someone is watching.
    QObject::connect(&guests, &Guests::asks, &app, [&, noted = QString(), quiet = QDeadlineTimer()](const QString &name, const QString &address) mutable {
        qInfo("Asking about %s", qPrintable(address));
        // One note a minute about the same one is enough.
        if (address == noted && !quiet.hasExpired())
            return;
        if (!window || !window->isActive()) {
            noted = address;
            quiet = QDeadlineTimer(60000);
            tell(Stage::tr("%1 (%2) wants to show something").arg(name, address), Stage::tr("Open “Cast to this TV” to say yes or no."));
        }
    });
    QObject::connect(&stage, &Stage::failed, &app, [&](const QString &why) {
        if (!window || !window->isVisible())
            tell(Stage::tr("Cast to this TV"), why);
    });
    if (line.isSet(quiet))
        settle();
    else
        QMetaObject::invokeMethod(&app, show, Qt::QueuedConnection);
    return app.exec();
}

#include "main.moc"
