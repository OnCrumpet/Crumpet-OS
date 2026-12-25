#include "film.h"
#include <QCoreApplication>
#include <QTimer>

using namespace Qt::StringLiterals;

Film::~Film()
{
    if (!m_process)
        return;
    m_process->disconnect(this);
    m_process->closeWriteChannel();
    if (!m_process->waitForFinished(1000))
        m_process->kill();
}

void Film::play(const QString &path, const QString &title, int turn, qint64 start, const QString &app, const QString &around)
{
    if (m_process)
        return;
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        while (m_process && m_process->canReadLine()) {
            const QString said = QString::fromUtf8(m_process->readLine()).trimmed();
            if (said.startsWith("at "_L1)) {
                const auto place = said.section(u' ', 1, 1).toLongLong(), duration = said.section(u' ', 2, 2).toLongLong();
                if (duration > 0)
                    Q_EMIT reached(place, duration);
            } else if (said == "closed"_L1)
                QCoreApplication::quit();
            else if (said != "shown"_L1)
                done(said);
            else if (m_window)
                m_window->hide();
        }
    });
    connect(m_process, &QProcess::finished, this, [this] { done(u"failed"_s); });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            done(u"failed"_s);
    });
    m_process->start(QStringLiteral(HELPER), {u"video"_s, path, title, QString::number(turn), QString::number(start), app, around});
    Q_EMIT playingChanged();
}

void Film::done(const QString &how)
{
    QProcess *process = m_process;
    if (!process)
        return;
    m_process = nullptr;
    process->disconnect(this);
    const auto end = [process] {
        connect(process, &QProcess::finished, process, &QObject::deleteLater);
        if (process->state() == QProcess::NotRunning)
            process->deleteLater();
        process->closeWriteChannel(); // It ends when it hears nothing more from here.
        QTimer::singleShot(3000, process, &QProcess::kill);
    };
    // First this window, then the other one goes: else the home screen thinks that the app was
    // closed, and comes to the front.
    if (m_window && !m_window->isVisible()) {
        connect(m_window, &QQuickWindow::frameSwapped, process, [process, end] { QTimer::singleShot(150, process, end); }, Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
        m_window->showFullScreen();
    } else {
        end();
    }
    Q_EMIT playingChanged();
    Q_EMIT ended(how);
}
