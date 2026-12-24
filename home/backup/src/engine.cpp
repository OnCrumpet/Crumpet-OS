#include "engine.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QFile>
#include <QJSEngine>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>

using namespace Qt::StringLiterals;

Engine::Engine(const QString &program, QObject *parent)
    : QObject(parent)
    , m_program(program)
{
    QFile edition(u"/usr/lib/crumpet-os/edition"_s);
    m_edition = edition.open(QIODevice::ReadOnly) ? QString::fromUtf8(edition.readAll()).trimmed() : u"tv"_s;
    m_often.setInterval(1000);
    connect(&m_often, &QTimer::timeout, this, &Engine::look);
    m_often.start();
    connect(this, &Engine::lookingChanged, this, &Engine::look);
    look();
}

void Engine::run(const QStringList &command, const QString &input, const std::function<void(const QVariantMap &)> &done)
{
    auto *process = new QProcess(this);
    process->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(process, &QProcess::finished, this, [process, done] {
        const auto lines = process->readAllStandardOutput().trimmed().split('\n');
        auto answer = QJsonDocument::fromJson(lines.last()).object().toVariantMap();
        if (answer.isEmpty())
            answer[u"error"_s] = u"failed"_s;
        process->deleteLater();
        done(answer);
    });
    connect(process, &QProcess::errorOccurred, this, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return; // It says so by finishing.
        process->deleteLater();
        done({{u"error"_s, u"failed"_s}});
    });
    process->start(m_program, command);
    process->write(input.toUtf8() + '\n');
    process->closeWriteChannel();
}

void Engine::ask(const QStringList &command, const QString &input, const QJSValue &done)
{
    run(command, input, [this, done](const QVariantMap &answer) {
        look();
        if (QJSEngine *js = qjsEngine(this); js && done.isCallable())
            done.call({js->toScriptValue(answer)});
    });
}

void Engine::look()
{
    if (!m_asking) {
        m_asking = true;
        run({u"status"_s}, {}, [this](const QVariantMap &answer) {
            m_asking = false;
            if (answer != m_state) {
                m_state = answer;
                Q_EMIT changed();
            }
        });
    }
    if (m_looking && !m_askingPlaces) {
        m_askingPlaces = true;
        run({u"places"_s}, {}, [this](const QVariantMap &answer) {
            m_askingPlaces = false;
            if (const auto places = answer[u"places"_s].toList(); places != m_places) {
                m_places = places;
                Q_EMIT placesChanged();
            }
        });
    }
}

void Engine::restartDevice()
{
    auto call = QDBusMessage::createMethodCall(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s, u"Reboot"_s);
    QDBusConnection::systemBus().asyncCall(call << false);
}
