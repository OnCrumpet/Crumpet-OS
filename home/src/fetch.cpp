#include "fetch.h"
#include "decide.h"
#include <QDebug>
#include <QTimer>
#include <utility>

using namespace Qt::StringLiterals;

Fetch::Fetch(QSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    // What did not come before this program ended is tried again when somebody asks for it.
    m_coming = m_failed = m_settings->value(u"coming"_s).toStringList();
}

QVariantMap Fetch::coming() const
{
    QVariantMap all;
    for (const QString &id : m_coming)
        all.insert(id, m_failed.contains(id) ? u"failed"_s : u"comes"_s);
    return all;
}

void Fetch::add(const QString &id)
{
    if (m_here.contains(id) || decide::addingOf(id).isEmpty() || (m_coming.contains(id) && !m_failed.contains(id)))
        return;
    m_failed.removeAll(id);
    m_coming.removeAll(id);
    m_coming << id;
    m_settings->setValue(u"coming"_s, m_coming);
    Q_EMIT changed();
    next();
}

// One after the other: Flatpak would let the second wait for the first anyway, and its time would run.
void Fetch::next()
{
    if (m_process)
        return;
    const auto one = std::find_if(m_coming.cbegin(), m_coming.cend(), [this](const QString &id) { return !m_failed.contains(id) && !m_arriving.contains(id); });
    if (one == m_coming.cend())
        return;
    const QString id = m_now = *one;
    QStringList command = decide::addingOf(id);
    auto *process = m_process = new QProcess(this);
    process->setStandardInputFile(QProcess::nullDevice());
    // In English, as howFar() reads it.
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"LC_ALL"_s, u"C.UTF-8"_s);
    process->setProcessEnvironment(environment);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        while (process->canReadLine()) {
            const int far = decide::howFar(QString::fromUtf8(process->readLine()));
            // It never goes back: Flatpak does so when it finds out that a part is larger.
            if (m_process == process && far > m_far)
                goesFurther(far);
        }
    });
    const auto ended = [this, process, id](bool well) {
        if (const QByteArray said = process->readAllStandardError().trimmed(); !said.isEmpty())
            qWarning() << "Adding" << id << "said:" << said;
        process->deleteLater();
        if (m_process != process)
            return;
        m_process = nullptr;
        goesFurther(-1);
        m_now.clear();
        // It is here when its entry is, and is not fetched a second time until then.
        if (well && m_coming.contains(id)) {
            const int time = m_arriving[id] = ++m_times;
            QTimer::singleShot(patience, this, [this, id, time] {
                if (m_arriving.value(id) != time)
                    return;
                m_arriving.remove(id);
                failed(id);
            });
        } else {
            failed(id);
        }
        QTimer::singleShot(0, this, &Fetch::next);
    };
    connect(process, &QProcess::finished, this, [ended](int code, QProcess::ExitStatus status) { ended(status == QProcess::NormalExit && code == 0); });
    connect(process, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            ended(false);
    });
    const QString program = command.takeFirst();
    process->start(program, command);
}

void Fetch::goesFurther(int far)
{
    if (std::exchange(m_far, far) != far)
        Q_EMIT further();
}

void Fetch::failed(const QString &id)
{
    if (!m_coming.contains(id) || m_failed.contains(id))
        return;
    m_failed << id;
    Q_EMIT changed();
    Q_EMIT couldNot(id);
}

void Fetch::giveUp(const QString &id)
{
    if (!m_coming.removeAll(id))
        return;
    m_failed.removeAll(id);
    m_arriving.remove(id);
    m_settings->setValue(u"coming"_s, m_coming);
    if (m_now == id) {
        QProcess *process = std::exchange(m_process, nullptr);
        goesFurther(-1);
        m_now.clear();
        // Its end is of no interest any more. Flatpak leaves nothing half done.
        process->disconnect(this);
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        if (!m_here.contains(id))
            process->terminate();
        QTimer::singleShot(0, this, &Fetch::next);
    }
    Q_EMIT changed();
}

void Fetch::see(const QStringList &here)
{
    m_here = here;
    const QStringList waited = m_coming;
    for (const QString &id : waited) {
        if (!here.contains(id))
            continue;
        giveUp(id);
        Q_EMIT came(id);
    }
}
