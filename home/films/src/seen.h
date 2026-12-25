// How far each film was seen. Its name is not written down, only a code made of its name and size.
#pragma once
#include "shelf.h"
#include <QDateTime>
#include <QSettings>

class SeenFilms
{
public:
    struct How {
        int part = 0;
        qint64 place = 0, duration = 0, when = 0; // Milliseconds, and seconds since 1970
        bool whole = false;
        double share() const { return whole ? 1 : duration > 0 ? double(place) / double(duration) : 0; }
    };
    explicit SeenFilms(const QString &file) : m_file(file, QSettings::IniFormat)
    {
        m_file.beginGroup("seen");
        const auto keys = m_file.childKeys();
        for (const QString &key : keys) {
            const QStringList said = m_file.value(key).toStringList();
            if (said.size() == 5)
                m_all[key] = {said[0].toInt(), said[1].toLongLong(), said[2].toLongLong(), said[3].toLongLong(), said[4] == QLatin1String("1")};
        }
    }
    How of(const QString &key) const { return m_all.value(key); }
    /// PARTS: how many files the film has, PART the one that plays.
    void reached(const QString &key, int part, int parts, qint64 place, qint64 duration)
    {
        const shelf::Seen seen = shelf::seen(place, duration);
        if (seen == shelf::Seen::No && part == 0) {
            // Started again from the beginning, or only looked at. What was known before stays until then.
            return;
        }
        put(key, {part, place, duration, now(), seen == shelf::Seen::Whole && part == parts - 1});
    }
    void setWhole(const QString &key, bool whole)
    {
        if (whole) {
            put(key, {0, 0, 0, now(), true});
        } else {
            m_all.remove(key);
            m_file.remove(key);
            m_file.sync();
        }
    }
private:
    static qint64 now() { return QDateTime::currentSecsSinceEpoch(); }
    void put(const QString &key, const How &how)
    {
        // The oldest go first: this file is read whole at each start.
        while (m_all.size() >= 5000 && !m_all.contains(key)) {
            const auto oldest = std::min_element(m_all.cbegin(), m_all.cend(), [](const How &a, const How &b) { return a.when < b.when; });
            m_file.remove(oldest.key());
            m_all.remove(oldest.key());
        }
        m_all[key] = how;
        m_file.setValue(key, QStringList{QString::number(how.part), QString::number(how.place), QString::number(how.duration), QString::number(how.when), how.whole ? QStringLiteral("1") : QStringLiteral("0")});
        m_file.sync(); // Someone may pull the plug while the film stands still.
    }
    QSettings m_file;
    QHash<QString, How> m_all;
};
