// How far somebody listened in each episode. A file of its own, as it is written while one plays.
#pragma once
#include <QHash>
#include <QString>

class Marks
{
public:
    explicit Marks(const QString &file);
    struct Mark {
        int at = 0, length = 0; // Seconds
        bool done = false;
        qint64 day = 0;         // When that was, in seconds since 1970
    };
    Mark of(const QString &id) const { return m_all.value(id); }
    /// In the last moments of an episode nobody comes back to it: then it is done.
    void set(const QString &id, int at, int length);
    void setDone(const QString &id, bool is);
    void forget();
    /// Whoever listens to one each day comes to this in more than five years. Then the oldest go.
    static constexpr int most = 2000;
private:
    void put(const QString &id, Mark mark);
    const QString m_file;
    QHash<QString, Mark> m_all;
};
