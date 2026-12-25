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

void Kids::send(const QJsonObject &what, const std::function<void(const QJsonObject &now)> &then)
{
    auto *line = new QLocalSocket(this);
    const auto once = std::make_shared<std::function<void(const QJsonObject &)>>([this, line, then, turn = ++m_asked](const QJsonObject &now) {
        line->disconnect(this);
        line->deleteLater();
        // It has answered a later one since: this answer, or that it gave up on this one, is no news.
        if (turn < m_heard)
            return then(now);
        if (!now.isEmpty())
            m_heard = turn;
        const QString who = now[u"who"].toString();
        const bool grown = who == "grown"_L1;
        const QString lent = grown || who.isEmpty() ? QString() : now[u"lent"].toString();
        m_phone = lent.isEmpty() ? QString() : now[u"phone"].toString();
        m_taken = !lent.isEmpty() && now[u"phone"].isString();
        m_only = !lent.isEmpty() && now[u"only"].toBool();
        m_keeps = !lent.isEmpty() && now[u"keeps"].toBool();
        setGrown(grown);
        if (std::exchange(m_lent, lent) != lent)
            Q_EMIT lentChanged();
        then(now);
        if (!grown && lent.isEmpty())
            Q_EMIT came();
    });
    const auto finish = [once](const QJsonObject &now) {
        if (const auto call = std::exchange(*once, {}))
            call(now);
    };
    connect(line, &QLocalSocket::connected, this, [line, what] { line->write(QJsonDocument(what).toJson(QJsonDocument::Compact) + '\n'); });
    connect(line, &QLocalSocket::readyRead, this, [line, finish] {
        if (line->canReadLine())
            finish(QJsonDocument::fromJson(line->readLine()).object());
    });
    connect(line, &QLocalSocket::errorOccurred, this, [finish] { finish({}); });
    QTimer::singleShot(8000, line, [finish] { finish({}); });
    line->connectToServer(m_socket);
}

void Kids::setGrown(bool grown)
{
    if (std::exchange(m_grown, grown) != grown)
        Q_EMIT grownChanged();
}

void Kids::ask(const std::function<void(bool)> &then)
{
    // A system that knows no children.
    if (!known()) {
        setGrown(true);
        return then(false);
    }
    send({{u"do"_s, u"status"_s}}, [this, then](const QJsonObject &) { then(!m_grown && m_lent.isEmpty()); });
}

void Kids::take(const QString &phone, const std::function<void(bool)> &then)
{
    if (!known())
        return then(false);
    const QString lent = m_lent;
    send({{u"do"_s, u"take"_s}, {u"lent"_s, lent}, {u"phone"_s, phone}}, [this, lent, phone, then](const QJsonObject &now) {
        then(!now.contains(u"error") && !lent.isEmpty() && m_lent == lent && m_phone == phone);
    });
}
