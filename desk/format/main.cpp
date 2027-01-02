// "Format a stick or memory card". The window only asks: format-stick finds the drives and erases one.
#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTranslator>

using namespace Qt::StringLiterals;

class Words : public QTranslator
{
public:
    Words()
    {
        for (const QString &language : QLocale().uiLanguages()) {
            const QString name = language.section(u'-', 0, 0);
            QFile file(QStringLiteral(SHARE_DIR "/words/%1.json").arg(name));
            if (name == "en"_L1 || file.open(QIODevice::ReadOnly)) {
                m_words = QJsonDocument::fromJson(file.isOpen() ? file.readAll() : QByteArray()).object();
                break;
            }
        }
    }
    QString translate(const char *, const char *text, const char *, int) const override { return m_words.value(QString::fromUtf8(text)).toString(); }
    bool isEmpty() const override { return m_words.isEmpty(); }

private:
    QJsonObject m_words;
};

class Drives : public QObject
{
    Q_OBJECT
public:
    /// Ends with found().
    Q_INVOKABLE void look()
    {
        run({u"list"_s}, [this](int code, const QByteArray &said) {
            const QJsonDocument list = QJsonDocument::fromJson(said);
            Q_EMIT found(code == 0 && list.isArray(), list.array().toVariantList());
        });
    }
    /// Ends with formatted(), and one word if it did not work.
    Q_INVOKABLE void format(const QString &id, const QString &kind, const QString &name)
    {
        run({u"format"_s, id, kind, name}, [this](int code, const QByteArray &said) {
            const QString why = QString::fromUtf8(said).trimmed();
            Q_EMIT formatted(code == 0 ? QString() : why.isEmpty() ? u"failed"_s : why);
        });
    }

Q_SIGNALS:
    void found(bool worked, const QVariantList &list);
    void formatted(const QString &trouble);

private:
    template<typename Then>
    void run(const QStringList &what, Then then)
    {
        auto *process = new QProcess(this);
        process->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        connect(process, &QProcess::finished, this, [process, then](int code, QProcess::ExitStatus how) {
            then(how == QProcess::NormalExit ? code : 1, process->readAllStandardOutput());
            process->deleteLater();
        });
        connect(process, &QProcess::errorOccurred, this, [process, then](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) { // finished() never comes then.
                then(1, {});
                process->deleteLater();
            }
        });
        process->start(QStringLiteral(LIB_DIR "/format-stick"), what);
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setDesktopFileName(u"io.github.oncrumpet.format"_s);
    app.setWindowIcon(QIcon::fromTheme(u"drive-removable-media-usb"_s));
    Words words;
    app.installTranslator(&words);
    QCommandLineParser parser;
    // Not as "--device": Qt Quick takes that one for itself, and then shows no window.
    parser.addPositionalArgument(u"device"_s, u"The drive to start with, such as /dev/sdb1."_s, u"[device]"_s);
    parser.addHelpOption();
    parser.process(app);
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    QQmlApplicationEngine engine;
    Drives drives;
    engine.rootContext()->setContextProperty(u"drives"_s, &drives);
    engine.setInitialProperties({{u"wanted"_s, parser.positionalArguments().value(0)}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl::fromLocalFile(QStringLiteral(SHARE_DIR "/Main.qml")));
    return app.exec();
}
#include "main.moc"
