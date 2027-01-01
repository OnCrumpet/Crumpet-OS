// crumpet-install: the screens that an install stick starts into. crumpet-installer.service starts it in a KWin of
// its own, as the first setup. What they ask for is done by /usr/lib/crumpet-os/installer.
#include "../../src/aloud.h"
#include "../../src/pads.h"
#include "../../src/pictures.h"
#include "../../setup/src/looks.h"
#include "../../setup/src/setup.h"
#include "engine.h"
#include <QCommandLineParser>
#include <QFile>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>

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
    app.setApplicationName(u"crumpet-install"_s);

    QCommandLineParser line;
    const QCommandLineOption from(u"from"_s, u"Take the interface from this folder, which has install/, setup/ and ui/ in it."_s, u"folder"_s, QStringLiteral(SHARE_DIR));
    const QCommandLineOption at(u"ask"_s, u"Where the part with administrator's rights listens."_s, u"socket"_s, u"/run/crumpet-os-installer"_s);
    line.addOptions({from, at});
    line.addHelpOption();
    line.process(app);
    const QString folder = line.value(from);

    Setup setup(folder + u"/setup"_s, {folder + u"/install/words"_s});
    Looks looks(setup.property("edition").toString());
    Pads pads;
    Typed typed(&pads);
    app.installEventFilter(&typed);
    Aloud aloud;
    const auto speak = [&] { aloud.setLanguage(setup.property("language").toString()); };
    QObject::connect(&setup, &Setup::changed, &aloud, speak);
    speak();
    Engine installer(line.value(at));
    QQmlApplicationEngine engine;
    Pictures::provideTo(&engine, folder + u"/ui"_s);
    engine.rootContext()->setContextProperty(u"setup"_s, &setup);
    engine.rootContext()->setContextProperty(u"device"_s, &looks);
    engine.rootContext()->setContextProperty(u"pads"_s, &pads);
    engine.rootContext()->setContextProperty(u"aloud"_s, &aloud);
    engine.rootContext()->setContextProperty(u"installer"_s, &installer);
    QObject::connect(&setup, &Setup::spoken, &engine, &QQmlEngine::retranslate);
    engine.load(QUrl::fromLocalFile(folder + u"/install/Install.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    // `start` gives up on one that never gets as far as showing something.
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    QObject::connect(window, &QQuickWindow::frameSwapped, &app, [] {
        QFile shown(qEnvironmentVariable("XDG_RUNTIME_DIR") + u"/crumpet-setup-shown"_s);
        if (!shown.open(QIODevice::WriteOnly))
            qWarning() << "Could not say that it is on the screen:" << shown.errorString();
    }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    return app.exec();
}
