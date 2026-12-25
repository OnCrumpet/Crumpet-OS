#include "family.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>
#include <memory>

using namespace Qt::StringLiterals;

void askForGrownUp(QObject *who, const std::function<void(bool)> &then)
{
    // The same place as in home/src/family.cpp. A system without the service knows no children.
    const QString place = qEnvironmentVariable("CRUMPET_FAMILY_SOCKET", familySocket);
    if (!QFile::exists(place) && !QFile::exists(familyUnit))
        return then(true);
    auto *line = new QLocalSocket(who);
    const auto answer = [line, then, done = std::make_shared<bool>(false)](bool grown) {
        if (std::exchange(*done, true))
            return;
        line->deleteLater();
        then(grown);
    };
    QObject::connect(line, &QLocalSocket::connected, line, [line] { line->write("{\"do\":\"status\"}\n"); });
    QObject::connect(line, &QLocalSocket::readyRead, line, [line, answer] {
        if (line->canReadLine())
            answer(QJsonDocument::fromJson(line->readLine()).object()[u"who"].toString() == "grown"_L1);
    });
    QObject::connect(line, &QLocalSocket::errorOccurred, line, [answer] { answer(false); });
    QTimer::singleShot(familyPatience, line, [answer] { answer(false); });
    line->connectToServer(place);
}
