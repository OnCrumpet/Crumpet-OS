#include "help.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

using namespace Qt::StringLiterals;

static QDBusPendingCall sound(const QString &what, const QVariant &value)
{
    auto message = QDBusMessage::createMethodCall(u"org.mobian_project.CallAudio"_s, u"/org/mobian_project/CallAudio"_s, u"org.mobian_project.CallAudio"_s, what);
    message << value;
    return QDBusConnection::sessionBus().asyncCall(message);
}

Help::Help(const QString &program, QObject *parent)
    : QObject(parent)
    , m_program(program)
{
    ask({u"numbers"_s}, [this](const QString &said, int) {
        if (const auto numbers = said.split(u'\n', Qt::SkipEmptyParts); !numbers.isEmpty()) {
            m_numbers = numbers;
            Q_EMIT numbersChanged();
        }
    });
    // A call that is going on already, as this page was closed or stopped: `call` joins it.
    ask({u"state"_s}, [this](const QString &said, int) {
        if (const QString number = said.trimmed().section(u' ', 1, 1); !number.isEmpty() && !busy())
            call(number);
    });
}

Help::~Help()
{
    // Only the one who listens goes. The call stays.
    if (m_call)
        m_call->disconnect(this);
}

void Help::ask(const QStringList &what, const std::function<void(const QString &, int)> &then)
{
    auto *one = new QProcess(this);
    connect(one, &QProcess::finished, this, [one, then] {
        then(QString::fromUtf8(one->readAllStandardOutput()), one->exitStatus() == QProcess::NormalExit ? one->exitCode() : -1);
        one->deleteLater();
    });
    connect(one, &QProcess::errorOccurred, this, [one, then](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return; // It finishes all the same.
        then({}, -1);
        one->deleteLater();
    });
    one->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    one->start(m_program, what);
}

void Help::become(const QString &state)
{
    m_state = state;
    Q_EMIT changed();
}

void Help::call(const QString &number)
{
    if (busy() || number.isEmpty())
        return;
    if (m_call) {
        m_call->disconnect(this);
        m_call->deleteLater();
    }
    m_asked = m_number = number;
    m_unsure = m_ending = false;
    become(u"calling"_s);
    m_call = new QProcess(this);
    m_call->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(m_call, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_call->canReadLine())
            read(QString::fromUtf8(m_call->readLine()).trimmed());
    });
    const auto over = [this] {
        // It always has a last word. Without one it was stopped, and nobody knows of the call.
        if (busy())
            become(u"failed"_s);
    };
    connect(m_call, &QProcess::finished, this, over);
    connect(m_call, &QProcess::errorOccurred, this, [this, over](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            over();
    });
    m_call->start(m_program, {u"call"_s, number});
}

void Help::read(const QString &line)
{
    const QString what = line.section(u' ', 0, 0), rest = line.section(u' ', 1);
    if (what == "dialing"_L1 || what == "ringing"_L1 || what == "active"_L1) {
        m_number = rest;
        if (what == "active"_L1 && !m_sound) {
            // KDE's telephone does this too. Whether somebody in need is heard is not left to it.
            m_sound = true;
            sound(u"SelectMode"_s, 1u);
        }
        become(what == "dialing"_L1 ? u"calling"_s : what);
    } else if (what == "unconfirmed"_L1) {
        m_unsure = true; // "ended" comes next.
    } else if (what == "ended"_L1 || what == "failed"_L1) {
        if (std::exchange(m_sound, false)) {
            sound(u"EnableSpeaker"_s, false);
            sound(u"SelectMode"_s, 0u);
        }
        if (std::exchange(m_loud, false))
            Q_EMIT loudChanged();
        become(what == "ended"_L1 ? what : rest == "not-an-emergency-number"_L1 ? u"refused"_s : u"failed"_s);
    }
}

void Help::hangUp()
{
    // The second of two would be refused, as there is no call any more, and that is no reason to doubt.
    if (std::exchange(m_ending, true))
        return;
    ask({u"hang-up"_s}, [this, of = m_call](const QString &, int code) {
        if (of != m_call)
            return; // That was about an earlier call.
        m_ending = false;
        // 2: ModemManager is quiet. The `call` that runs goes on trying, and says how it ended.
        if (code == 0 || code == 2)
            return;
        m_unsure = true;
        Q_EMIT changed();
    });
}

void Help::tone(const QString &key)
{
    ask({u"tone"_s, key}, [](const QString &, int) {});
}

void Help::forget()
{
    if (!busy())
        become({});
}

void Help::setLoud(bool loud)
{
    auto *watcher = new QDBusPendingCallWatcher(sound(u"EnableSpeaker"_s, loud), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, loud] {
        const QDBusPendingReply<bool> reply = *watcher;
        if (!reply.isError() && reply.value() && busy()) {
            m_loud = loud;
            Q_EMIT loudChanged();
        }
        watcher->deleteLater();
    });
}
