#include "filter.h"

QByteArray Filter::pick(QByteArrayView packets, const std::optional<Parts> &parts)
{
    QByteArray out;
    if (!parts)
        return out;
    for (; packets.size() >= packetSize; packets = packets.sliced(packetSize)) {
        const QByteArrayView one = packets.first(packetSize);
        if (one[0] != 0x47)
            continue;
        const int pid = (one[1] & 0x1f) << 8 | uchar(one[2]);
        const bool stream = parts->streams.contains(pid);
        if (pid != parts->map && pid != parts->clock && !stream)
            continue;
        if (stream)
            ++(one[3] & 0xc0 ? m_locked : m_open);
        // The list of all channels would name others too, so each list of parts gets a new one before it.
        if (pid == parts->map && one[1] & 0x40) {
            m_count = (m_count + 1) & 15;
            QByteArray list = QByteArray::fromHex("4740001000" "00b00d0001c10000");
            list[3] = char(0x10 | m_count);
            for (const int part : {m_program >> 8, m_program & 0xff, 0xe0 | pid >> 8, pid & 0xff})
                list += char(part);
            const quint32 crc = crcOf(QByteArrayView(list).sliced(5));
            for (int by = 24; by >= 0; by -= 8)
                list += char(crc >> by);
            out += list.leftJustified(packetSize, char(0xff));
        }
        out += one;
    }
    return out;
}
