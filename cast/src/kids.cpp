#include "kids.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

using namespace Qt::StringLiterals;

Kids::Kids(const QString &socket, const QString &unit, QObject *parent)
    : QObject(parent)
    , m_socket(socket)
    , m_unit(unit)
{
    m_again.setInterval(5000);
    connect(&m_again, &QTimer::timeout, this, [this] { ask([](bool) {}); });
}

void Kids::watch(bool on)
{
    if (!on || !known())
        m_again.stop();
    // This is called many times a second. Starting it again each time would put it off for ever.
    else if (!m_again.isActive())
        m_again.start();
}

bool Kids::known() const { return QFile::exists(m_socket) || (!m_unit.isEmpty() && QFile::exists(m_unit)); }

void Kids::ask(const std::function<void(bool)> &then)
{
    // A system that knows no children.
    if (!known())
        return then(false);
    auto *line = new QLocalSocket(this);
    auto finish = [this, line, then, done = false](bool child, const QString &lent = {}) mutable {
        if (std::exchange(done, true))
            return;
        line->disconnect(this);
        line->deleteLater();
        if (std::exchange(m_lent, lent) != lent)
            Q_EMIT lentChanged();
        then(child);
        if (child)
            Q_EMIT came();
    };
    const auto once = std::make_shared<decltype(finish)>(std::move(finish));
    connect(line, &QLocalSocket::connected, this, [line] { line->write("{\"do\":\"status\"}\n"); });
    connect(line, &QLocalSocket::readyRead, this, [line, once] {
        if (!line->canReadLine())
            return;
        const QJsonObject now = QJsonDocument::fromJson(line->readLine()).object();
        const QString who = now[u"who"].toString(), lent = now[u"lent"].toString();
        if (who == "grown"_L1)
            (*once)(false, {});
        else
            (*once)(who.isEmpty() || lent.isEmpty(), who.isEmpty() ? QString() : lent);
    });
    connect(line, &QLocalSocket::errorOccurred, this, [once] { (*once)(true, {}); });
    QTimer::singleShot(8000, line, [once] { (*once)(true, {}); });
    line->connectToServer(m_socket);
}
