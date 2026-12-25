// The kernel's interface to tuners: https://docs.kernel.org/userspace-api/media/dvb/index.html
#include "tuner.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QThread>
#include <fcntl.h>
#include <linux/dvb/dmx.h>
#include <linux/dvb/frontend.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

int retry(int fd, unsigned long what, auto *with)
{
    int is;
    do
        is = ::ioctl(fd, what, with);
    while (is < 0 && errno == EINTR);
    return is;
}

class Card : public Tuner
{
public:
    Card(int front, const QString &folder, const QStringList &systems) : m_front(front), m_folder(folder), m_systems(systems) {}
    ~Card() override
    {
        if (m_bytes >= 0)
            ::close(m_bytes);
        ::close(m_front);
    }
    QStringList systems() const override { return m_systems; }
    bool tune(const Place &place) override
    {
        // What is still under way belongs to the frequency before.
        if (m_bytes >= 0)
            ::close(std::exchange(m_bytes, -1));
        dtv_property clear{};
        clear.cmd = DTV_CLEAR;
        dtv_properties first{1, &clear};
        retry(m_front, FE_SET_PROPERTY, &first);

        dtv_property set[12]{};
        quint32 count = 0;
        const auto put = [&](quint32 what, quint32 value) { set[count].cmd = what; set[count++].u.data = value; };
        const bool atsc = place.system == "ATSC"_L1;
        put(DTV_DELIVERY_SYSTEM, atsc ? SYS_ATSC : place.system == "DVBT2"_L1 ? SYS_DVBT2 : SYS_DVBT);
        put(DTV_FREQUENCY, quint32(place.frequency));
        put(DTV_INVERSION, INVERSION_AUTO);
        if (atsc) {
            put(DTV_MODULATION, VSB_8);
        } else {
            // The signal says all the rest itself.
            put(DTV_BANDWIDTH_HZ, quint32(place.width));
            put(DTV_MODULATION, QAM_AUTO);
            put(DTV_CODE_RATE_HP, FEC_AUTO);
            put(DTV_CODE_RATE_LP, FEC_AUTO);
            put(DTV_TRANSMISSION_MODE, TRANSMISSION_MODE_AUTO);
            put(DTV_GUARD_INTERVAL, GUARD_INTERVAL_AUTO);
            put(DTV_HIERARCHY, HIERARCHY_AUTO);
        }
        put(DTV_TUNE, 0);
        dtv_properties all{count, set};
        if (retry(m_front, FE_SET_PROPERTY, &all) < 0)
            return false;

        // Everything that is on the frequency, so that its guide comes along for all of its channels.
        m_bytes = ::open(QFile::encodeName(m_folder + u"/demux0"_s).constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (m_bytes < 0)
            return false;
        ::ioctl(m_bytes, DMX_SET_BUFFER_SIZE, 4 << 20); // Two seconds, should the device be busy.
        dmx_pes_filter_params filter{};
        filter.pid = 0x2000;
        filter.input = DMX_IN_FRONTEND;
        filter.output = DMX_OUT_TSDEMUX_TAP;
        filter.pes_type = DMX_PES_OTHER;
        filter.flags = DMX_IMMEDIATE_START;
        return retry(m_bytes, DMX_SET_PES_FILTER, &filter) == 0;
    }
    bool locked() override
    {
        fe_status_t status{};
        return retry(m_front, FE_READ_STATUS, &status) == 0 && status & FE_HAS_LOCK;
    }
    bool there() override
    {
        fe_status_t status{};
        return retry(m_front, FE_READ_STATUS, &status) == 0 || errno != ENODEV;
    }
    qint64 read(char *to, qint64 size, int wait) override
    {
        pollfd one{m_bytes, POLLIN, 0};
        if (::poll(&one, 1, wait) <= 0)
            return 0;
        const qint64 got = ::read(m_bytes, to, size_t(size));
        if (got >= 0)
            return got;
        // EOVERFLOW: this program was too slow, and the kernel has thrown some away.
        return errno == EAGAIN || errno == EINTR || errno == EOVERFLOW || errno == ETIMEDOUT ? 0 : -1;
    }
private:
    const int m_front;
    int m_bytes = -1;
    const QString m_folder;
    const QStringList m_systems;
};

/// Recorded or made-up frequencies in a folder, to try the app without a tuner: CRUMPET_LIVE_AIR names it,
/// and a file in it is called as its place, such as "ATSC-473000000.ts". It comes as fast as from the air.
class Recorded : public Tuner
{
public:
    explicit Recorded(const QString &folder) : m_folder(folder)
    {
        for (const QString &name : QDir(m_folder).entryList({u"*.ts"_s}))
            if (const QString system = name.section(u'-', 0, 0); !m_systems.contains(system))
                m_systems << system;
    }
    /// As it was when it was opened, also once it is pulled out: a real one is asked only then too.
    QStringList systems() const override { return m_systems; }
    bool tune(const Place &place) override
    {
        m_file.close();
        m_file.setFileName(m_folder + u"/%1-%2.ts"_s.arg(place.system).arg(place.frequency));
        if (m_file.open(QIODevice::ReadOnly))
            measure();
        m_since.start();
        m_sent = 0;
        return true;
    }
    bool locked() override { return m_file.isOpen() && m_file.exists() && m_since.elapsed() > 200; }
    bool there() override { return QDir(m_folder).exists(); }
    qint64 read(char *to, qint64 size, int wait) override
    {
        if (!there())
            return -1;
        const auto due = [&] { return m_file.isOpen() ? qint64((m_since.elapsed() - 200) * m_rate / 1000) / 188 * 188 - m_sent : 0; };
        if (due() < 188 || !m_file.exists())
            QThread::msleep(ulong(wait));
        const qint64 much = qMin(due(), size / 188 * 188);
        if (much <= 0 || !m_file.exists())
            return 0;
        if (m_file.atEnd())
            m_file.seek(0);
        const qint64 got = m_file.read(to, much);
        m_sent += qMax<qint64>(got, 0);
        return qMax<qint64>(got, 0);
    }
private:
    /// How many bytes a second, from the clock that is in it.
    void measure()
    {
        const QByteArray all = m_file.read(40'000'000);
        m_file.seek(0);
        qint64 first = -1, last = -1, from = 0, to = 0;
        int whose = -1;
        for (qsizetype at = 0; at + 188 <= all.size(); at += 188) {
            const auto *p = reinterpret_cast<const uchar *>(all.constData()) + at;
            if (!(p[3] & 0x20) || p[4] < 7 || !(p[5] & 0x10))
                continue;
            const int pid = (p[1] & 31) << 8 | p[2];
            const qint64 clock = qint64(p[6]) << 25 | p[7] << 17 | p[8] << 9 | p[9] << 1 | p[10] >> 7;
            if (first < 0) {
                first = clock;
                from = at;
                whose = pid;
            } else if (pid == whose) {
                last = clock;
                to = at;
            }
        }
        m_rate = last > first ? double(to - from) * 90000 / double(last - first) : 1'000'000;
    }
    const QString m_folder;
    QStringList m_systems;
    QFile m_file;
    QElapsedTimer m_since;
    qint64 m_sent = 0;
    double m_rate = 0;
};

QStringList cards()
{
    QStringList all;
    const QDir dvb(u"/dev/dvb"_s);
    for (const QString &card : dvb.entryList({u"adapter*"_s}, QDir::Dirs))
        all << dvb.filePath(card);
    return all;
}

}

bool Tuner::plugged()
{
    if (const QString folder = qEnvironmentVariable("CRUMPET_LIVE_AIR"); !folder.isEmpty())
        return QDir(folder).exists();
    return !cards().isEmpty();
}

Tuner::Found Tuner::open()
{
    Found found;
    if (const QString folder = qEnvironmentVariable("CRUMPET_LIVE_AIR"); !folder.isEmpty()) {
        found.any = QDir(folder).exists();
        if (found.any)
            found.tuner = std::make_unique<Recorded>(folder);
        return found;
    }
    for (const QString &folder : cards()) {
        // A second one on the same card shares its parts with the first, and is not used.
        const int front = ::open(QFile::encodeName(folder + u"/frontend0"_s).constData(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (front < 0) {
            found.any |= errno != ENOENT;
            found.busy |= errno == EBUSY;
            continue;
        }
        found.any = true;
        dtv_property ask{};
        ask.cmd = DTV_ENUM_DELSYS;
        dtv_properties one{1, &ask};
        QStringList systems;
        if (retry(front, FE_GET_PROPERTY, &one) == 0)
            for (quint32 i = 0; i < ask.u.buffer.len; ++i)
                switch (ask.u.buffer.data[i]) {
                case SYS_ATSC: systems << u"ATSC"_s; break;
                case SYS_DVBT: systems << u"DVBT"_s; break;
                case SYS_DVBT2: systems << u"DVBT2"_s; break;
                }
        if (!systems.isEmpty()) {
            found.tuner = std::make_unique<Card>(front, folder, systems);
            found.busy = found.other = false;
            return found;
        }
        found.other = true;
        ::close(front);
    }
    return found;
}
