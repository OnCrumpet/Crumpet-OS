// What is decided without a network, a screen or a phone to ask, so that it can be tested alone.
#pragma once
#include <QByteArray>
#include <QHostAddress>
#include <QString>
#include <optional>

namespace decide {

/// What someone types if their phone cannot scan: eight characters that nobody mixes up.
QString newCode();
/// The code as it was typed: any case, with or without the dash, O for 0 and I or L for 1. Empty
/// when it cannot be one.
QString readCode(const QString &typed);
/// "K7QM3XPA" as it is shown: "K7QM-3XPA".
QString showCode(const QString &code);

/// A home network this device is on.
struct Net {
    QHostAddress address;
    int prefix = 0;
};
/// Whether something with this address may talk to us at all: only from one of our own networks.
bool isNear(const QHostAddress &who, const QList<Net> &nets);
/// Whether it is this device itself.
bool isOwn(const QHostAddress &who, const QList<QHostAddress> &ours);
/// The address to show, of several: one that home networks use, if there is one.
QHostAddress best(const QList<Net> &nets);
/// Whether a page was asked for by one of our addresses. A web page elsewhere can give this
/// device a name of its own, and would then be let in by the browser as if it came from here.
bool isOurs(const QByteArray &host, const QList<Net> &nets, quint16 port);

/// The buttons of the remote on the phone, as the kernel numbers them. 0 for anything else.
int keyFor(const QString &name);

/// The start of what a browser asks for.
struct Ask {
    QByteArray method, path, host, origin;
    bool socket = false; ///< it wants to go on talking (a WebSocket)
};
/// Nothing if it is not finished yet or makes no sense; `bad` tells which.
std::optional<Ask> readAsk(const QByteArray &start, bool *bad);

/// A name that cannot leave its folder, hide itself or look like something else.
QString safeName(const QString &name);
/// "Photo (2).jpg" for `again` 2.
QString another(const QString &name, int again);
enum class Shelf { Pictures, Videos, Downloads };
Shelf shelfFor(const QString &name);
/// A web address that a phone wants to see on the TV, as it is given to the browser. Empty for anything
/// else: files on this device, other kinds of links, or a name and password in front of the address.
QString webLink(const QString &sent);
/// "iPhone" or "Android phone", from how its browser introduces itself.
QString phoneKind(const QString &agent);

}
