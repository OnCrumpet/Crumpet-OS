// What one frequency carries: its channels, and what is on. Read from the bytes a tuner hands over,
// which come as packets of 188. Knows no tuner and no screen, so the tests use it alone.
#pragma once
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QMap>
#include <QSet>
#include <QString>
#include <optional>

struct Programme {
    qint64 start = 0; // seconds since 1970
    int length = 0;
    QString title, about;
    int id = 0;
    qint64 end() const { return start + length; }
    bool operator==(const Programme &) const = default;
};
/// By when they start.
using Guide = QMap<qint64, Programme>;

struct Service {
    int program = 0;       // which part of the frequency it is
    int major = 0, minor = 0; // 5.1, as North America counts. In the DVB countries only major, or 0
    QString name, guide;   // guide: its name in Mux::guides
    bool radio = false, encrypted = false, hidden = false;
    bool operator==(const Service &) const = default;
};

/// What belongs to one channel.
struct Parts {
    int map = 0, clock = 0; // the packets with the list of its parts, and with its clock
    QSet<int> streams;
    bool encrypted = false, video = false;
    bool operator==(const Parts &) const = default;
};

constexpr int packetSize = 188;
quint32 crcOf(QByteArrayView bytes);

/// Tables come cut into packets. This puts one kind of them together.
class Sections
{
public:
    /// Calls `then` with each whole and undamaged table that ends in this packet.
    template<class Then> void add(QByteArrayView packet, Then then)
    {
        const bool begins = packet[1] & 0x40;
        const int kind = (packet[3] >> 4) & 3, count = packet[3] & 15;
        if (!(kind & 1))
            return;
        const int skip = 4 + (kind & 2 ? 1 + uchar(packet[4]) : 0);
        if (skip >= packetSize)
            return;
        QByteArrayView load = packet.sliced(skip);
        const bool follows = count == ((m_count + 1) & 15);
        if (m_count == count && !begins)
            return; // sent twice
        m_count = count;
        if (!follows)
            m_bytes.clear();
        if (begins) {
            const int until = uchar(load[0]);
            load = load.sliced(1);
            if (until > load.size())
                return m_bytes.clear();
            if (!m_bytes.isEmpty()) {
                m_bytes += load.first(until);
                take(then);
            }
            m_bytes = load.sliced(until).toByteArray();
        } else if (!m_bytes.isEmpty()) {
            m_bytes += load;
        }
        take(then);
    }
private:
    template<class Then> void take(Then &then)
    {
        while (m_bytes.size() >= 3 && uchar(m_bytes[0]) != 0xff) {
            const qsizetype size = 3 + ((uchar(m_bytes[1]) & 15) << 8 | uchar(m_bytes[2]));
            if (m_bytes.size() < size)
                return;
            const QByteArray one = m_bytes.first(size);
            m_bytes.remove(0, size);
            // The ones without a checksum only tell the time.
            if (size >= 12 && uchar(one[1]) & 0x80 && crcOf(one) == 0)
                then(one);
        }
        if (!m_bytes.isEmpty() && uchar(m_bytes[0]) == 0xff)
            m_bytes.clear();
    }
    QByteArray m_bytes;
    int m_count = -1;
};

class Mux
{
public:
    /// PLACE names the frequency, for the guides of North America, whose names mean nothing elsewhere.
    explicit Mux(bool atsc = false, const QString &place = {});
    /// Whole packets.
    void add(QByteArrayView packets);
    /// Its channels, once `knowsServices`.
    QList<Service> services() const;
    bool knowsServices() const { return !m_programs.isEmpty() && !m_named.isEmpty(); }
    /// Also what is only sent every few seconds: the numbers of the channels.
    bool knowsNumbers() const { return knowsServices() && (m_atsc || m_numbered); }
    /// For a station that does not say what its channels are called: those with a picture.
    QList<Service> nameless() const;
    std::optional<Parts> parts(int program) const;
    const QHash<QString, Guide> &guides() const { return m_guides; }
    /// Goes up with each change of what is above.
    int changes() const { return m_changes; }

private:
    void table(int pid, const QByteArray &one);
    void programs(QByteArrayView body, int stream);
    void map(int pid, int program, QByteArrayView body);
    void names(QByteArrayView body, int stream);
    void numbers(QByteArrayView body);
    void events(QByteArrayView body, int service, quint64 key);
    void lists(QByteArrayView body);
    void channels(QByteArrayView body);
    void atscEvents(QByteArrayView body, int source, quint64 key);
    void atscText(QByteArrayView body);
    bool hold(qint64 size);
    void put(const QString &guide, quint64 key, QList<Programme> found);
    QString guideOf(int source) const { return m_place + u':' + QString::number(source); }

    const bool m_atsc;
    const QString m_place;
    qint64 m_held = 0;
    int m_changes = 0, m_leap = 18, m_stream = -1;
    bool m_numbered = false;
    QHash<int, Sections> m_sections;
    QHash<quint64, quint32> m_known;        // tables, and their checksums
    QHash<quint64, QList<qint64>> m_brought; // tables, and which programmes they told of
    QHash<int, int> m_programs;              // program, and where its list of parts is
    QHash<int, Parts> m_parts;
    QMap<int, Service> m_named;
    QHash<quint32, int> m_number;            // by frequency and program, and by program alone with none before it
    QHash<QString, Guide> m_guides;
    QHash<quint32, QString> m_texts;         // North America sends the long texts apart
};
