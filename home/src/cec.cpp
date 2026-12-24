#include "cec.h"

namespace cec {

// From the HDMI specification, supplement 1. The kernel has them in linux/cec.h, which not every
// system that runs the tests has.
enum Kind : uchar {
    Refuse = 0x00, ImageOn = 0x04, GiveDeck = 0x1a, Deck = 0x1b, Standby = 0x36, Key = 0x44, KeyUp = 0x45, SetName = 0x47,
    RouteChange = 0x80, Route = 0x81, Showing = 0x82, WhoShows = 0x85, ShowThis = 0x86, AskMenu = 0x8d, Menu = 0x8e, GivePower = 0x8f, Power = 0x90
};
enum Pressed : uchar { ExitKey = 0x0d, BlueKey = 0x71, StoppedDeck = 0x1a };

static QByteArray bytes(std::initializer_list<int> all)
{
    QByteArray said;
    for (const int one : all)
        said += char(one);
    return said;
}

static int number(const QByteArray &says, int at)
{
    return says.size() < at + 2 ? nowhere : uchar(says[at]) << 8 | uchar(says[at + 1]);
}

int socketIn(const QByteArray &edid)
{
    // Pieces of 128 bytes. Those with number 2 hold, from byte 4 to where byte 2 says, a list of
    // blocks: a kind and a length in one byte, then the content.
    for (qsizetype piece = 128; piece + 128 <= edid.size(); piece += 128) {
        if (edid[piece] != 2)
            continue;
        const qsizetype end = piece + qMin(127, int(uchar(edid[piece + 2])));
        for (qsizetype at = piece + 4; at < end;) {
            const int kind = uchar(edid[at]) >> 5, length = edid[at] & 31;
            // The one of HDMI's makers begins with their number, and then the socket.
            if (kind == 3 && length >= 5 && at + length < end && edid.sliced(at + 1, 3) == bytes({0x03, 0x0c, 0x00}))
                return number(edid, at + 4);
            at += 1 + length;
        }
    }
    return nowhere;
}

QList<Message> Talk::show()
{
    // Some TVs are confused by anything else before the first one.
    QList<Message> all{{tv, bytes({ImageOn})}};
    if (m_socket != nowhere) {
        m_shown = true;
        all << Message{everyone, bytes({Showing, m_socket >> 8, m_socket & 255})};
    }
    return all;
}

QList<Message> Talk::leave()
{
    if (!std::exchange(m_shown, false))
        return {};
    return {{tv, bytes({Standby})}};
}

Heard Talk::hear(int from, int to, const QByteArray &says, qint64 now)
{
    if (says.isEmpty())
        return {};
    const bool toAll = to == everyone;
    const auto answer = [&](std::initializer_list<int> what) { return toAll || from == unnamed ? Heard{} : Heard{{{from, bytes(what)}}}; };
    const Message here{everyone, bytes({Showing, m_socket >> 8, m_socket & 255})};
    const bool placed = m_socket != nowhere;
    switch (const int kind = uchar(says[0])) {
    case ShowThis:
        m_shown = placed && number(says, 1) == m_socket;
        return m_shown ? Heard{{here}} : Heard{};
    case RouteChange: // From where, and to where.
        m_shown = placed && number(says, 3) == m_socket;
        return m_shown ? Heard{{here}} : Heard{};
    case Route:
        m_shown = placed && number(says, 1) == m_socket;
        return m_shown ? Heard{{here}} : Heard{};
    case Showing:
        m_shown = placed && number(says, 1) == m_socket;
        return {};
    case WhoShows:
        return m_shown ? Heard{{here}} : Heard{};
    case Standby:
        if (from != tv) // An amplifier may be turned off alone.
            return {};
        m_key = -1;
        return {{}, Did::TurnedOff, std::exchange(m_shown, false)};
    case SetName:
        if (from == tv)
            m_name = QString::fromLatin1(says.sliced(1)).trimmed();
        return {};
    case GivePower:
        return answer({Power, 0});
    case GiveDeck: // Many TVs only pass their keys on to what answers this and the next.
        return answer({Deck, StoppedDeck});
    case AskMenu:
        return answer({Menu, 0});
    case Key: {
        if (says.size() < 2)
            return {};
        const int key = uchar(says[1]);
        // Keys only go to what the TV shows. This program may not have been there when it changed.
        m_shown = m_shown || (placed && from == tv);
        if (key != m_key || now - m_last > silentAfter) {
            m_key = key;
            m_since = now;
            m_told = false;
            m_last = now;
            return {{}, key == BlueKey ? Did::AskedMenu : Did::Nothing};
        }
        m_last = now;
        if (key != ExitKey || m_told || now - m_since < holdAfter)
            return {};
        m_told = true;
        return {{}, Did::HeldBack};
    }
    case KeyUp:
        m_key = -1;
        return {};
    case Refuse:
    case Power:
    case Menu:
    case Deck:
        return {};
    default:
        return answer({Refuse, kind, 0});
    }
}

}
