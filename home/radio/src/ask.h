// Asks a website for something that a stranger named: only over https, never at home, and no more than so much.
#pragma once
#include "stations.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <functional>

/// Leads an address somewhere else, to try the app without the internet.
using Way = std::function<QString(const QString &address)>;

inline QNetworkReply *askWebsite(QNetworkAccessManager &net, const QString &address, qint64 most, const Way &way = {})
{
    QNetworkRequest request{QUrl(way ? way(address) : address)};
    // Nothing about the person or the device.
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("CrumpetOS-Listen/1.0"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(20000);
    auto *reply = net.get(request);
    // Much on the internet has moved, and every step of the way could lead home.
    QObject::connect(reply, &QNetworkReply::redirected, reply, [reply, tried = bool(way)](const QUrl &to) {
        if (tried || (to.scheme() == QLatin1String("https") && stations::isOutside(to.toString(QUrl::FullyEncoded))))
            Q_EMIT reply->redirectAllowed();
        else
            reply->abort();
    });
    // "downloadProgress" comes only now and then, and much fits in between.
    QObject::connect(reply, &QNetworkReply::readyRead, reply, [reply, most] { if (reply->bytesAvailable() > most) reply->abort(); });
    return reply;
}
