#include "engine.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <memory>

using namespace Qt::StringLiterals;

void Engine::ask(const QJsonObject &request)
{
    const QString what = request["do"_L1].toString();
    auto *line = new QLocalSocket(this);
    // Whether the last word was heard. If it never comes, nobody knows how it ended.
    auto over = std::make_shared<bool>(false);
    const auto read = [this, line, what, over] {
        while (line->canReadLine()) {
            const auto answer = QJsonDocument::fromJson(line->readLine()).object();
            if (answer.contains("done"_L1) || answer.contains("failed"_L1) || answer.contains("disks"_L1))
                *over = true;
            hear(what, answer);
        }
    };
    const auto end = [this, line, what, over, read] {
        read();
        if (!std::exchange(*over, true))
            hear(what, {{u"failed"_s, u"lost"_s}, {u"detail"_s, line->errorString()}});
        line->deleteLater();
    };
    connect(line, &QLocalSocket::readyRead, this, read);
    connect(line, &QLocalSocket::disconnected, this, end);
    connect(line, &QLocalSocket::errorOccurred, this, [line, end](QLocalSocket::LocalSocketError error) {
        // After the others "disconnected" comes too.
        if (error != QLocalSocket::PeerClosedError && line->state() != QLocalSocket::ConnectedState)
            end();
    });
    connect(line, &QLocalSocket::connected, this, [line, request] { line->write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n'); });
    line->connectToServer(m_place);
}

void Engine::hear(const QString &what, const QJsonObject &answer)
{
    if (what == "look"_L1) {
        m_looking = false;
        // Something else was wanted in the meantime, so this is no answer any more.
        if (std::exchange(m_again, false)) {
            look(m_more);
            return;
        }
    }
    if (answer.contains("failed"_L1)) {
        if (what == "look"_L1)
            Q_EMIT looked();
        Q_EMIT failed(what, answer["failed"_L1].toString(), answer["detail"_L1].toString());
    } else if (answer.contains("disks"_L1)) {
        m_disks = answer["disks"_L1].toArray().toVariantList();
        m_version = answer["version"_L1].toString();
        m_plan = answer["plan"_L1].toObject().toVariantMap();
        Q_EMIT looked();
    } else if (answer.contains("percent"_L1)) {
        if (answer.contains("at"_L1))
            m_at = answer["at"_L1].toString();
        // The last word about one part can arrive after the first about the next.
        m_percent = qMax(m_percent, answer["percent"_L1].toInt());
        Q_EMIT moved();
    } else if (answer["done"_L1].toBool() && what == "put"_L1) {
        m_percent = 100;
        Q_EMIT moved();
        Q_EMIT done(answer["notes"_L1].toVariant().toStringList());
    } else if (answer["done"_L1].toBool() && what == "shell"_L1) {
        Q_EMIT back();
    }
}

static QJsonObject with(const QVariantMap &more, std::initializer_list<std::pair<QString, QJsonValue>> own)
{
    QJsonObject request = QJsonObject::fromVariantMap(more);
    for (const auto &[name, value] : own)
        request[name] = value;
    return request;
}

void Engine::look(const QVariantMap &more)
{
    const bool same = more == m_more;
    m_more = more;
    if (std::exchange(m_looking, true)) {
        m_again |= !same;
        return;
    }
    Q_EMIT looked();
    ask(with(more, {{u"do"_s, u"look"_s}}));
}

void Engine::put(const QVariantMap &disk, const QString &how, const QString &language, bool aloud, const QVariantMap &more)
{
    m_at = u"writing"_s;
    m_percent = 0;
    Q_EMIT moved();
    ask(with(more, {{u"do"_s, u"put"_s}, {u"disk"_s, disk[u"id"_s].toString()}, {u"seen"_s, disk[u"seen"_s].toString()}, {u"how"_s, how}, {u"language"_s, language}, {u"aloud"_s, aloud}}));
}

void Engine::then(const QString &what) { ask({{u"do"_s, what}}); }
