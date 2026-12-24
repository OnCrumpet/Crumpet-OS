// crumpet-keyboard: the on-screen keyboard of Crumpet OS on a phone. KWin starts it, tells it
// about the text field that has the focus, and shows it at the bottom of the screen.
#include "keyboard.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"crumpet-keyboard"_s);
    app.setDesktopFileName(u"io.github.oncrumpet.keyboard"_s);
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser line;
    const QCommandLineOption from(u"data"_s, u"Take the interface and the layouts from this folder."_s, u"folder"_s, QStringLiteral(DATA_DIR));
    line.addOption(from);
    line.addHelpOption();
    line.process(app);

    InputMethod method;
    Panel panel;
    if (!method.isActive() || !panel.isActive()) {
        qCritical("Only KWin can start this, as its keyboard: see README.md.");
        return 1;
    }
    Keyboard keyboard(line.value(from), &method);
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(u"keyboard"_s, &keyboard);
    engine.load(QUrl::fromLocalFile(line.value(from) + u"/ui/Main.qml"_s));
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    panel.take(window);
    keyboard.setWindow(window);
    return app.exec();
}
