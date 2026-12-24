// Files on their way from one phone, one after the other. They are only ever put away, under a
// name of their own: nothing is opened, started or replaced.
#pragma once
#include <QFile>
#include <QString>
#include <memory>

class Arrivals
{
public:
    ~Arrivals() { drop(); }
    /// Takes away what was half there when the device was turned off.
    static void tidy();
    /// Why it cannot come, or nothing.
    QString begin(const QString &name, qint64 size);
    QString take(const QByteArray &part);
    bool isComing() const { return bool(m_file); }
    qint64 got() const { return m_got; }
    bool isWhole() const { return m_file && m_got == m_size; }
    /// The whole file, for `fsync`, or -1. Whoever asked closes it. A long video takes seconds to reach
    /// the disk, and nobody should wait for that with a button held down.
    int handle();
    /// Puts the whole file in its place. Why it did not work, or nothing.
    QString keep();
    void drop();
    /// Where the last one went.
    QString place() const { return m_place; }

    /// Never filled up: a device without room cannot update itself, or even sign in.
    /// It can be a little less for some seconds: btrfs counts only what has reached the disk.
    static constexpr qint64 leaveFree = 1024LL * 1024 * 1024;
    /// How much is free where a folder is. A test can say something else.
    static qint64 (*room)(const QString &folder);

private:
    std::unique_ptr<QFile> m_file;
    QString m_name, m_folder, m_place;
    qint64 m_size = 0, m_got = 0;
    /// What all phones together have announced and not sent yet.
    static qint64 s_ahead;
};
