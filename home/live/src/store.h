// What was received in the last while, so that one can pause live television and go back a little.
// Normally it is only the last half minute, in memory. While somebody has paused, or watches behind what
// is live, it goes on in a file on the disk, up to half an hour. The file has no name, so it is gone when
// the app ends, however that happens.
#pragma once
#include <QByteArray>
#include <QList>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>

class Store
{
public:
    /// MEMORY: bytes to keep there. FOLDER: where the file may be. MOST: how large it may get.
    Store(qint64 memory, const QString &folder, qint64 most);
    ~Store();
    /// NOW in milliseconds. Only from one thread.
    void add(QByteArrayView bytes, qint64 now);
    /// Up to SIZE bytes from PLACE on, and moves it on. Waits until there are some. What is gone already is
    /// left out. 0 when STOP is set or the store was closed.
    qint64 read(qint64 &place, char *to, qint64 size, const std::atomic<bool> &stop);
    void wake() { m_more.notify_all(); }
    void close();
    /// Whether to keep more than what fits into memory.
    void setLong(bool is);
    qint64 begin() const;
    qint64 end() const;
    /// The place that was received at this time, or the nearest.
    qint64 placeAt(qint64 time) const;
    qint64 timeAt(qint64 place) const;
    /// Nothing more fits, and the oldest is being dropped.
    bool full() const;
private:
    struct Piece {
        qint64 place, time;
        qsizetype size;
        QByteArray bytes; // empty when it is in the file
        int slot = -1;
    };
    void drop();
    static constexpr qsizetype pieceSize = 256 * 1024;
    const qint64 m_memory, m_most;
    qint64 m_room; // m_most, or less where the disk was full before that
    const QString m_folder;
    mutable std::mutex m_lock;
    std::condition_variable m_more;
    std::deque<Piece> m_pieces;
    QList<int> m_free;
    int m_slots = 0, m_file = -1, m_begun = 0;
    qint64 m_end = 0, m_inMemory = 0;
    bool m_long = false, m_closed = false, m_full = false, m_broken = false, m_stuck = false;
};
