// What is decided without a network, a screen or a sender to ask, so that it can be tested alone.
#pragma once
#include <QHostAddress>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>

/// One thing to show: a film, a song, a picture, or the live screen of a computer.
struct Item {
    QUrl url;
    QByteArray content;   ///< a list of a film's parts, sent instead of an address
    QString mime, title;
    QStringList headers;  ///< "Name: value", for whoever keeps the film
    double start = 0, speed = 1, showFor = 0;
    double volume = -1;   ///< 0 to 1, or as it is
};

namespace rules {

/// Whether the TV may fetch this. Never from itself, from a file, or in a way that is not the web's.
bool mayFetch(const QUrl &url, const QList<QHostAddress> &own);
/// Whether an address is one of this device itself, in whatever way it is written.
bool isSelf(const QHostAddress &address, const QList<QHostAddress> &own);
/// A name or title from outside, made fit to be shown: one line, no tricks with the writing direction.
QString plain(const QString &text, int most);

/// Whether it comes from a device in the house, such as the phone that sent it.
bool isFromHome(const Item &item);
bool isScreen(const Item &item);
bool isPicture(const Item &item);
bool isSound(const Item &item);

/// "1:02:03" for UPnP, and back. -1 when it is none.
QString clock(double seconds);
double seconds(const QString &clock);

/// What FCast's Play brings: one thing, or a list with where to begin. Empty when it makes no sense.
QList<Item> readPlay(const QJsonObject &play, int *at);

/// How long an answer counts, in seconds: a yes from the last use, a no from when it was given.
inline constexpr int yesFor = 2 * 60 * 60, noFor = 10 * 60;

/// Names in answers to those who look for the TV ("_fcast._tcp.local"). Empty when `packet` asks for
/// nothing or is broken.
struct Question { QByteArray name; quint16 type; };
QList<Question> readQuestions(const QByteArray &packet);
/// Says where the TV can be found. `seconds` is 0 to say goodbye.
QByteArray whereToFind(const QString &name, const QByteArray &host, const QHostAddress &address, quint16 port, quint32 seconds);

}
