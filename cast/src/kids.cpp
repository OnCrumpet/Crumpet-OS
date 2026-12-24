#include "kids.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

using namespace Qt::StringLiterals;

Kids::Kids(const QString &socket, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
{
    m_again.setInterval(5000);
    connect(&m_again, &QTimer::timeout, this, [this] { ask([](bool) {}); });
}

void Kids::watch(bool on)
{
    if (on && QFile::exists(m_socket))
        m_again.start();
    else
        m_again.stop();
}

void Kids::ask(const std::function<void(bool)> &then)
{
    // A system that knows no children.
    if (!QFile::exists(m_socket))
        return then(false);
    auto *line = new QLocalSocket(this);
    auto finish = [this, line, then, done = false](bool child) mutable {
        if (std::exchange(done, true))
            return;
        line->disconnect(this);
        line->deleteLater();
        then(child);
        if (child)
            Q_EMIT came();
    };
    const auto once = std::make_shared<decltype(finish)>(std::move(finish));
    connect(line, &QLocalSocket::connected, this, [line] { line->write("{\"do\":\"status\"}\n"); });
    connect(line, &QLocalSocket::readyRead, this, [line, once] {
        if (line->canReadLine())
            (*once)(QJsonDocument::fromJson(line->readLine()).object()[u"who"].toString() != "grown"_L1);
    });
    connect(line, &QLocalSocket::errorOccurred, this, [once] { (*once)(true); });
    QTimer::singleShot(8000, line, [once] { (*once)(true); });
    line->connectToServer(m_socket);
}
