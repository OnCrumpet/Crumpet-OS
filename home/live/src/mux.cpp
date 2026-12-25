#include "mux.h"
#include "text.h"
#include <QDateTime>
#include <array>

using namespace Qt::StringLiterals;

namespace {
int two(QByteArrayView bytes, qsizetype at) { return uchar(bytes[at]) << 8 | uchar(bytes[at + 1]); }
quint32 four(QByteArrayView bytes, qsizetype at) { return quint32(two(bytes, at)) << 16 | quint32(two(bytes, at + 2)); }
int digits(char byte) { return (uchar(byte) >> 4) * 10 + (byte & 15); }

/// Calls `then` with the kind and the content of each descriptor.
template<class Then> void descriptors(QByteArrayView bytes, Then then)
{
    while (bytes.size() >= 2) {
        const int size = uchar(bytes[1]);
        if (bytes.size() < 2 + size)
            return;
        then(uchar(bytes[0]), bytes.sliced(2, size));
        bytes = bytes.sliced(2 + size);
    }
}
/// The part of BYTES that begins at AT and is SIZE long, or as much of it as there is.
QByteArrayView part(QByteArrayView bytes, qsizetype at, qsizetype size)
{
    return at >= bytes.size() ? QByteArrayView() : bytes.sliced(at, qMin(size, bytes.size() - at));
}
constexpr int programsAt = 0, numbersAt = 0x10, namesAt = 0x11, eventsAt = 0x12, atscAt = 0x1ffb;
/// Whoever has a transmitter can send anything. This is far more than a real frequency has: programmes of one
/// channel, how far ahead they are, channels, and bytes of guide in all.
constexpr int most = 2000, mostAhead = 15 * 86400, mostServices = 500, mostNumbers = 20000;
constexpr qint64 mostHeld = 48 << 20;
}

quint32 crcOf(QByteArrayView bytes)
{
    static const auto table = [] {
        std::array<quint32, 256> all;
        for (quint32 i = 0; i < 256; ++i) {
            quint32 one = i << 24;
            for (int bit = 0; bit < 8; ++bit)
                one = one << 1 ^ (one & 0x80000000 ? 0x04c11db7 : 0);
            all[i] = one;
        }
        return all;
    }();
    quint32 crc = 0xffffffff;
    for (const char byte : bytes)
        crc = crc << 8 ^ table[(crc >> 24 ^ uchar(byte)) & 0xff];
    return crc;
}

Mux::Mux(bool atsc, const QString &place) : m_atsc(atsc), m_place(place)
{
    m_sections.insert(programsAt, {});
    for (const int pid : atsc ? QList<int>{atscAt} : QList<int>{numbersAt, namesAt, eventsAt})
        m_sections.insert(pid, {});
}

void Mux::add(QByteArrayView packets)
{
    for (; packets.size() >= packetSize; packets = packets.sliced(packetSize)) {
        const QByteArrayView packet = packets.first(packetSize);
        // Damaged by a weak signal, or encrypted.
        if (packet[0] != 0x47 || packet[1] & 0x80 || packet[3] & 0xc0)
            continue;
        const int pid = two(packet, 1) & 0x1fff;
        if (const auto found = m_sections.find(pid); found != m_sections.end()) {
            // A table can lead to more places to look at, which moves the others.
            QList<QByteArray> whole;
            found->add(packet, [&](const QByteArray &one) { whole << one; });
            for (const QByteArray &one : std::as_const(whole))
                table(pid, one);
        }
    }
}

void Mux::table(int pid, const QByteArray &one)
{
    const int kind = uchar(one[0]), of = two(one, 3), number = uchar(one[6]);
    if (!(one[5] & 1))
        return; // of the future
    // The tables for other frequencies look the same but for what comes behind the head.
    const quint64 where = kind >= 0x4e && kind <= 0x6f && one.size() >= 16 ? four(one, 8) : 0;
    const quint64 key = quint64(kind) << 56 | quint64(number) << 48 | quint64(of) << 32 | (where ^ quint64(pid) << 16);
    const quint32 sum = four(one, one.size() - 4);
    if (const auto known = m_known.constFind(key); known != m_known.cend() && *known == sum)
        return;
    if (m_known.size() > 50000)
        m_known.clear(), m_brought.clear();
    m_known[key] = sum;
    const int before = m_changes++;
    const QByteArrayView body = QByteArrayView(one).sliced(8, one.size() - 12);
    if (pid == programsAt && kind == 0x00)
        programs(body, of);
    else if (kind == 0x02 && m_programs.value(of) == pid)
        map(pid, of, body);
    else if (pid == namesAt && kind == 0x42)
        names(body, of);
    else if (pid == numbersAt && kind == 0x40)
        numbers(body);
    else if (pid == eventsAt && kind >= 0x4e && kind <= 0x6f)
        events(body, of, key);
    else if (pid == atscAt && kind == 0xc7)
        lists(body);
    else if (pid == atscAt && (kind == 0xc8 || kind == 0xc9))
        channels(body);
    else if (pid == atscAt && kind == 0xcd && body.size() >= 6)
        m_leap = uchar(body[5]);
    else if (m_atsc && kind == 0xcb)
        atscEvents(body, of, key);
    else if (m_atsc && kind == 0xcc)
        atscText(body);
    else
        m_changes = before;
}

void Mux::programs(QByteArrayView body, int stream)
{
    m_stream = stream;
    for (; body.size() >= 4; body = body.sliced(4))
        if (const int program = two(body, 0), pid = two(body, 2) & 0x1fff; program && pid >= 0x20 && pid != 0x1fff && (m_programs.size() < mostServices || m_programs.contains(program))) {
            m_programs[program] = pid;
            m_sections[pid];
        }
}

void Mux::map(int pid, int program, QByteArrayView body)
{
    if (body.size() < 4)
        return;
    Parts parts{pid, two(body, 0) & 0x1fff, {}, false, false};
    const auto locked = [&](int kind, QByteArrayView) { parts.encrypted |= kind == 0x09; };
    const int about = two(body, 2) & 0xfff;
    descriptors(part(body, 4, about), locked);
    for (qsizetype at = 4 + about; at + 5 <= body.size();) {
        const int kind = uchar(body[at]), size = two(body, at + 3) & 0xfff;
        parts.streams << (two(body, at + 1) & 0x1fff);
        // MPEG-1, MPEG-2, MPEG-4, H.264, H.265
        parts.video |= kind == 0x01 || kind == 0x02 || kind == 0x10 || kind == 0x1b || kind == 0x24 || kind == 0x80;
        descriptors(part(body, at + 5, size), locked);
        at += 5 + size;
    }
    m_parts[program] = parts;
}

void Mux::names(QByteArrayView body, int stream)
{
    if (body.size() < 3)
        return;
    const int network = two(body, 0);
    for (qsizetype at = 3; at + 5 <= body.size();) {
        Service one;
        one.program = two(body, at);
        one.encrypted = body[at + 3] & 0x10;
        one.guide = u"%1.%2.%3"_s.arg(network).arg(stream).arg(one.program);
        const int size = two(body, at + 3) & 0xfff;
        bool shown = false;
        descriptors(part(body, at + 5, size), [&](int kind, QByteArrayView about) {
            if (kind != 0x48 || about.size() < 3)
                return;
            const int type = uchar(about[0]), maker = uchar(about[1]);
            one.radio = type == 0x02 || type == 0x07 || type == 0x0a;
            // The kinds with a picture: EN 300 468, table 89. The rest is data.
            shown = one.radio || type == 0x01 || type == 0x11 || (type >= 0x16 && type <= 0x20);
            one.name = text::dvb(part(about, 3 + maker, about.size() > 2 + maker ? uchar(about[2 + maker]) : 0));
        });
        if (shown && (m_named.size() < mostServices || m_named.contains(one.program)))
            m_named[one.program] = one;
        else
            m_named.remove(one.program);
        at += 5 + size;
    }
}

void Mux::numbers(QByteArrayView body)
{
    if (body.size() < 2)
        return;
    // Behind the part about the whole network comes a list with its frequencies.
    m_numbered = true;
    for (qsizetype at = 4 + (two(body, 0) & 0xfff); at + 6 <= body.size();) {
        const int stream = two(body, at), size = two(body, at + 4) & 0xfff;
        descriptors(part(body, at + 6, size), [&](int kind, QByteArrayView list) {
            if (kind != 0x83)
                return;
            // Another frequency can have a program of the same number. Which frequency this is may only be known later.
            for (; list.size() >= 4; list = list.sliced(4))
                if (const int number = two(list, 2) & 0x3ff; number && m_number.size() < mostNumbers)
                    m_number[quint32(stream) << 16 | quint32(two(list, 0))] = m_number[quint32(two(list, 0))] = number;
        });
        at += 6 + size;
    }
}

void Mux::events(QByteArrayView body, int service, quint64 key)
{
    if (body.size() < 6)
        return;
    const QString guide = u"%1.%2.%3"_s.arg(two(body, 2)).arg(two(body, 0)).arg(service);
    QList<Programme> found;
    for (qsizetype at = 6; at + 12 <= body.size();) {
        Programme one;
        one.id = two(body, at);
        const int size = two(body, at + 10) & 0xfff;
        // Days since 17 November 1858, then hours, minutes and seconds, a digit in each half byte.
        if (two(body, at + 2) != 0xffff)
            one.start = (two(body, at + 2) - 40587) * 86400LL + digits(body[at + 4]) * 3600 + digits(body[at + 5]) * 60 + digits(body[at + 6]);
        one.length = digits(body[at + 7]) * 3600 + digits(body[at + 8]) * 60 + digits(body[at + 9]);
        QString brief;
        QByteArray rest;
        descriptors(part(body, at + 12, size), [&](int kind, QByteArrayView about) {
            if (kind == 0x4d && about.size() >= 5 && one.title.isEmpty()) {
                const int title = uchar(about[3]);
                one.title = text::dvb(part(about, 4, title));
                if (about.size() > 4 + title)
                    brief = text::dvb(part(about, 5 + title, uchar(about[4 + title])));
            } else if (kind == 0x4e && about.size() >= 6) {
                const int items = uchar(about[4]);
                if (about.size() <= 5 + items)
                    return;
                // Cut anywhere, also within a word. Each piece says again how it is written.
                const QByteArrayView piece = part(about, 6 + items, uchar(about[5 + items]));
                const int says = piece.isEmpty() || uchar(piece[0]) >= 0x20 ? 0 : piece[0] == 0x10 ? 3 : 1;
                rest += rest.isEmpty() ? piece : part(piece, says, piece.size());
            }
        });
        const QString more = text::dvb(rest);
        // The long text often begins with the short one again.
        one.about = more.startsWith(brief) ? more : brief.isEmpty() ? more : more.isEmpty() ? brief : brief + u' ' + more;
        found << one;
        at += 12 + size;
    }
    put(guide, key, found);
}

void Mux::lists(QByteArrayView body)
{
    if (body.size() < 3)
        return;
    int count = two(body, 1);
    for (qsizetype at = 3; count > 0 && at + 11 <= body.size(); --count) {
        const int kind = two(body, at), pid = two(body, at + 2) & 0x1fff;
        // The guide for the next hours and days, and its long texts
        if (((kind >= 0x100 && kind < 0x180) || (kind >= 0x200 && kind < 0x280)) && pid >= 0x20 && pid != 0x1fff)
            m_sections[pid];
        at += 11 + (two(body, at + 9) & 0xfff);
    }
}

void Mux::channels(QByteArrayView body)
{
    int count = body.size() > 1 ? uchar(body[1]) : 0;
    for (qsizetype at = 2; count > 0 && at + 32 <= body.size(); --count) {
        Service one;
        for (int i = 0; i < 14; i += 2)
            if (const int sign = two(body, at + i))
                one.name += QChar(sign);
        one.name = one.name.simplified();
        const quint32 number = four(body, at + 13) & 0x000fffff;
        one.major = number >> 10 & 0x3ff;
        one.minor = number & 0x3ff;
        one.program = two(body, at + 24);
        const int flags = two(body, at + 26), type = flags & 0x3f;
        one.encrypted = flags & 0x2000;
        one.hidden = flags & 0x1000;
        one.radio = type == 3;
        one.guide = guideOf(two(body, at + 28));
        // 0 and 0xffff: not on the air, or an old analogue one. Type 2 is TV, 7 and 9 are later kinds of it.
        if (one.program && one.program != 0xffff && (type == 2 || type == 3 || type == 7 || type == 9)
            && (m_named.size() < mostServices || m_named.contains(one.program)))
            m_named[one.program] = one;
        at += 32 + (two(body, at + 30) & 0x3ff);
    }
}

void Mux::atscEvents(QByteArrayView body, int source, quint64 key)
{
    QList<Programme> found;
    int count = body.size() > 1 ? uchar(body[1]) : 0;
    for (qsizetype at = 2; count > 0 && at + 12 <= body.size(); --count) {
        Programme one;
        one.id = two(body, at) & 0x3fff;
        // Seconds since 6 January 1980, without the leap seconds that were added since.
        one.start = four(body, at + 2) + 315964800LL - m_leap;
        one.length = four(body, at + 5) & 0x000fffff;
        const int title = uchar(body[at + 9]);
        one.title = text::atsc(part(body, at + 10, title));
        one.about = m_texts.value(quint32(source) << 16 | quint32(one.id));
        found << one;
        if (at + 12 + title > body.size())
            break;
        at += 12 + title + (two(body, at + 10 + title) & 0xfff);
    }
    put(guideOf(source), key, found);
}

void Mux::atscText(QByteArrayView body)
{
    if (body.size() < 6 || (body[4] & 3) != 2)
        return; // about the channel itself
    const quint32 what = four(body, 1);
    const int source = what >> 16, id = (what & 0xffff) >> 2;
    const QString about = text::atsc(body.sliced(5));
    if (hold(about.size() * 2 + 64))
        m_texts[quint32(source) << 16 | quint32(id)] = about;
    if (const auto guide = m_guides.find(guideOf(source)); guide != m_guides.end())
        for (Programme &one : *guide)
            if (one.id == id)
                one.about = about;
}

/// Before SIZE more bytes are kept. Real ones never get there. Should one, it starts anew: whoever uses this
/// has the guide already, and it is sent again and again.
bool Mux::hold(qint64 size)
{
    m_held += size;
    if (m_held < mostHeld)
        return true;
    m_held = 0;
    m_guides.clear();
    m_texts.clear();
    m_brought.clear();
    m_known.clear();
    return false;
}

void Mux::put(const QString &name, quint64 key, QList<Programme> found)
{
    qint64 size = 200;
    for (const Programme &one : std::as_const(found))
        size += 200 + (one.title.size() + one.about.size()) * 2;
    if (!hold(size))
        return;
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    Guide &guide = m_guides[name];
    QList<qint64> starts;
    for (const Programme &one : std::as_const(found))
        if (one.start > 0 && one.length > 0)
            starts << one.start;
    // What this table no longer has was moved or dropped. What runs now is also in another table.
    for (const qint64 old : m_brought.value(key))
        if (old > now && !starts.contains(old))
            guide.remove(old);
    m_brought[key] = starts;
    for (const Programme &one : std::as_const(found)) {
        if (one.start <= 0 || one.length <= 0 || one.end() < now - 86400 || one.start > now + mostAhead || (guide.size() >= most && !guide.contains(one.start)))
            continue;
        Programme &here = guide[one.start];
        // The table for "now and next" often has less to say.
        const QString about = here.title == one.title && here.about.size() > one.about.size() ? here.about : one.about;
        here = one;
        here.about = about;
    }
}

QList<Service> Mux::services() const
{
    QList<Service> all;
    for (Service one : m_named) {
        if (!m_programs.contains(one.program))
            continue; // on another frequency
        if (!m_atsc)
            one.major = m_number.value(quint32(m_stream) << 16 | quint32(one.program), m_number.value(quint32(one.program)));
        if (const auto parts = m_parts.constFind(one.program); parts != m_parts.cend())
            one.encrypted |= parts->encrypted;
        all << one;
    }
    return all;
}

std::optional<Parts> Mux::parts(int program) const
{
    const auto found = m_parts.constFind(program);
    return found == m_parts.cend() ? std::nullopt : std::optional(*found);
}

QList<Service> Mux::nameless() const
{
    QList<Service> all;
    for (const auto &[program, parts] : m_parts.asKeyValueRange()) {
        Service one;
        one.program = program;
        one.encrypted = parts.encrypted;
        one.guide = m_place + u":p"_s + QString::number(program);
        if (parts.video)
            all << one;
    }
    std::sort(all.begin(), all.end(), [](const Service &a, const Service &b) { return a.program < b.program; });
    return all;
}
