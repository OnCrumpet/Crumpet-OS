#include "marks.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

using namespace Qt::StringLiterals;

Marks::Marks(const QString &file) : m_file(file)
{
    QFile from(file);
    if (!from.open(QIODevice::ReadOnly))
        return;
    const auto all = QJsonDocument::fromJson(from.readAll()).object();
    for (auto one = all.begin(); one != all.end(); ++one) {
        const auto parts = one->toArray();
        m_all[one.key()] = {qMax(0, parts[0].toInt()), qMax(0, parts[1].toInt()), parts[2].toBool(), parts[3].toInteger()};
    }
}

void Marks::put(const QString &id, Mark mark)
{
    if (id.isEmpty())
        return;
    mark.day = QDateTime::currentSecsSinceEpoch();
    m_all[id] = mark;
    while (m_all.size() > most)
        m_all.erase(std::min_element(m_all.begin(), m_all.end(), [](const Mark &a, const Mark &b) { return a.day < b.day; }));
    QJsonObject out;
    for (auto one = m_all.cbegin(); one != m_all.cend(); ++one)
        out[one.key()] = QJsonArray{one->at, one->length, one->done, one->day};
    QDir().mkpath(QFileInfo(m_file).path());
    // Without a word when it fails: nobody can do anything about it in the middle of an episode.
    if (QSaveFile file(m_file); file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(out).toJson(QJsonDocument::Compact)) > 0)
        file.commit();
}

void Marks::set(const QString &id, int at, int length)
{
    // A few seconds are only a look into it.
    if (at < 10 && !m_all.contains(id))
        return;
    const bool over = length > 0 && at >= length - qMin(60, length / 20);
    put(id, {over ? 0 : at, length, over});
}

void Marks::setDone(const QString &id, bool is)
{
    put(id, {0, of(id).length, is});
}

void Marks::forget()
{
    m_all.clear();
    QFile::remove(m_file);
}
