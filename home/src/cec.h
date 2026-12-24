// What is said between a TV and what is plugged into it, over the wire for that in an HDMI cable
// (CEC). Only what to answer: no device is touched here, so that it can be tested alone.
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>
#include <optional>

namespace cec {

constexpr int nowhere = 0xffff;
constexpr int tv = 0, unnamed = 15, everyone = 15;

/// Which of the TV's sockets this is, as the screen tells it in its EDID, or `nowhere`.
int socketIn(const QByteArray &edid);

struct Message {
    int to;
    QByteArray says; ///< what kind it is, and what belongs to that
    bool operator==(const Message &) const = default;
};

/// What the person did with the TV or its remote.
enum class Did { Nothing, TurnedOff, HeldBack, AskedMenu };

struct Heard {
    QList<Message> answers;
    Did did = Did::Nothing;
    bool wasShown = false; ///< for `TurnedOff`: it was this device that went dark
};

class Talk
{
public:
    /// A TV keeps its Home key to itself, so Back does it when it is held this long.
    static constexpr int holdAfter = 900;
    /// A TV repeats a held key at least this often. One that stops without a word let go.
    static constexpr int silentAfter = 600;

    /// The socket and the place on the wire that were given to this device.
    void setPlace(int socket)
    {
        m_socket = socket;
        m_shown = m_shown && socket != nowhere;
    }
    Heard hear(int from, int to, const QByteArray &says, qint64 now);
    /// Turns the TV on and has it show this device. The first of these has to go first.
    QList<Message> show();
    /// Turns the TV off, but only if this device is what it shows.
    QList<Message> leave();
    /// The TV shows this device, as far as was heard.
    bool shown() const { return m_shown; }
    /// What the TV calls itself.
    QString name() const { return m_name; }

private:
    int m_socket = nowhere;
    bool m_shown = false;
    QString m_name;
    int m_key = -1;
    qint64 m_since = 0, m_last = 0;
    bool m_told = false;
};

}
