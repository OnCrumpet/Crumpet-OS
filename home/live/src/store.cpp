#include "store.h"
#include <QDir>
#include <QFile>
#include <algorithm>
#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <unistd.h>

Store::Store(qint64 memory, const QString &folder, qint64 most) : m_memory(qMax<qint64>(memory, 4 * pieceSize)), m_most(most), m_room(most), m_folder(folder) {}

Store::~Store()
{
    close();
    if (m_file >= 0)
        ::close(m_file);
}

void Store::add(QByteArrayView bytes, qint64 now)
{
    std::unique_lock lock(m_lock);
    // A new piece twice a second at least, as it is by pieces that one finds a time again.
    if (m_pieces.empty() || m_pieces.back().slot >= 0 || m_pieces.back().size + bytes.size() > pieceSize || now - m_pieces.back().time > 500) {
        m_pieces.push_back({m_end, now, 0, {}, -1});
        m_pieces.back().bytes.reserve(qMax<qsizetype>(bytes.size(), 4096));
    }
    m_pieces.back().bytes += bytes;
    m_pieces.back().size += bytes.size();
    m_end += bytes.size();
    m_inMemory += bytes.size();
    m_more.notify_all();

    while (m_inMemory > m_memory && m_pieces.size() > 1) {
        if (!m_long || m_broken) {
            m_full = m_long;
            drop();
            continue;
        }
        // The oldest one that is still in memory goes to the disk.
        const auto next = std::find_if(m_pieces.begin(), m_pieces.end(), [](const Piece &piece) { return piece.slot < 0; });
        if (next == m_pieces.end() || next + 1 == m_pieces.end())
            break;
        if (m_stuck) { // What is on the disk stays, and of what came later only the newest: a gap between them.
            m_inMemory -= next->size;
            m_pieces.erase(next);
            continue;
        }
        if (m_free.isEmpty() && (m_slots + 1) * qint64(pieceSize) > m_room) {
            m_full = true;
            if (next == m_pieces.begin()) {
                drop();
                continue;
            }
            while (m_free.isEmpty() && m_pieces.front().slot >= 0)
                drop();
        }
        const int slot = m_free.isEmpty() ? m_slots++ : m_free.takeLast();
        const QByteArray whole = next->bytes;
        const qint64 which = next->place;
        if (m_file < 0) {
            QDir().mkpath(m_folder);
            m_file = ::open(QFile::encodeName(m_folder).constData(), O_TMPFILE | O_RDWR | O_CLOEXEC, 0600);
            // Btrfs writes what is changed to a new place, and has none when the disk is full. Others don't know this.
            if (int flags = FS_NOCOW_FL; m_file >= 0)
                ::ioctl(m_file, FS_IOC_SETFLAGS, &flags);
        }
        // A slow disk is not to hold up the picture. Only this thread takes pieces away.
        const int file = m_file, since = m_begun;
        lock.unlock();
        const bool good = file >= 0 && ::pwrite(file, whole.constData(), size_t(whole.size()), qint64(slot) * pieceSize) == whole.size();
        lock.lock();
        if (since != m_begun)
            continue; // Somebody is back at what is live, and the file was emptied meanwhile.
        if (!good) {
            // The disk is full, or there is none, and then memory has to do. What it has already stays, and from
            // now on the newest takes the place of the oldest, if at least that works. This one is not tried again.
            if (m_pieces.front().slot < 0)
                m_broken = true;
            else if (m_room)
                m_room = 0;
            else
                m_stuck = true;
            continue;
        }
        const auto there = std::find_if(m_pieces.begin(), m_pieces.end(), [which](const Piece &piece) { return piece.place == which; });
        if (there == m_pieces.end()) {
            m_free << slot;
            continue;
        }
        m_inMemory -= there->size;
        there->bytes.clear();
        there->slot = slot;
    }
}

void Store::drop()
{
    const Piece &old = m_pieces.front();
    if (old.slot >= 0)
        m_free << old.slot;
    else
        m_inMemory -= old.size;
    m_pieces.pop_front();
}

qint64 Store::read(qint64 &place, char *to, qint64 size, const std::atomic<bool> &stop)
{
    std::unique_lock lock(m_lock);
    m_more.wait(lock, [&] { return stop || m_closed || m_end > place; });
    if (stop || m_closed)
        return 0;
    place = qMax(place, m_pieces.front().place);
    auto piece = std::upper_bound(m_pieces.begin(), m_pieces.end(), place, [](qint64 at, const Piece &one) { return at < one.place; }) - 1;
    if (place >= piece->place + piece->size) // It was in a gap.
        place = (++piece)->place;
    const qint64 in = place - piece->place, much = qMin<qint64>(size, piece->size - in);
    if (piece->slot < 0)
        std::copy_n(piece->bytes.constData() + in, much, to);
    else if (::pread(m_file, to, size_t(much), qint64(piece->slot) * pieceSize + in) != much)
        return 0;
    place += much;
    return much;
}

void Store::close()
{
    const std::lock_guard lock(m_lock);
    m_closed = true;
    m_more.notify_all();
}

void Store::setLong(bool is)
{
    const std::lock_guard lock(m_lock);
    if (is == m_long)
        return;
    m_long = is;
    m_full = false;
    if (is)
        return;
    while (!m_pieces.empty() && m_pieces.front().slot >= 0)
        drop();
    m_free.clear();
    m_slots = 0;
    ++m_begun;
    m_broken = m_stuck = false;
    m_room = m_most;
    if (m_file >= 0 && ::ftruncate(m_file, 0) != 0)
        m_broken = true;
}

qint64 Store::begin() const
{
    const std::lock_guard lock(m_lock);
    return m_pieces.empty() ? 0 : m_pieces.front().place;
}

qint64 Store::end() const
{
    const std::lock_guard lock(m_lock);
    return m_end;
}

qint64 Store::placeAt(qint64 time) const
{
    const std::lock_guard lock(m_lock);
    if (m_pieces.empty())
        return 0;
    const auto after = std::upper_bound(m_pieces.begin(), m_pieces.end(), time, [](qint64 at, const Piece &one) { return at < one.time; });
    return after == m_pieces.begin() ? after->place : (after - 1)->place;
}

qint64 Store::timeAt(qint64 place) const
{
    const std::lock_guard lock(m_lock);
    if (m_pieces.empty())
        return 0;
    const auto after = std::upper_bound(m_pieces.begin(), m_pieces.end(), place, [](qint64 at, const Piece &one) { return at < one.place; });
    return after == m_pieces.begin() ? after->time : (after - 1)->time;
}

bool Store::full() const
{
    const std::lock_guard lock(m_lock);
    return m_full;
}
