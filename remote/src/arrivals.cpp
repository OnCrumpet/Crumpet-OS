#include "arrivals.h"
#include "decide.h"
#include "disk.h"
#include "seal.h"
#include <QCoreApplication>
#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStorageInfo>

using namespace Qt::StringLiterals;

qint64 Arrivals::s_ahead = 0;
qint64 (*Arrivals::room)(const QString &) = [](const QString &folder) { return QStorageInfo(folder).bytesAvailable(); };

static QString say(const char *words) { return QCoreApplication::translate("Arrivals", words); }

static QString folderFor(decide::Shelf shelf)
{
    const auto place = [](QStandardPaths::StandardLocation where) { return QStandardPaths::writableLocation(where); };
    // The same in every language: a folder must not change its name with the language.
    switch (shelf) {
    case decide::Shelf::Pictures: return place(QStandardPaths::PicturesLocation) + u"/From phones"_s;
    case decide::Shelf::Videos: return place(QStandardPaths::MoviesLocation) + u"/From phones"_s;
    case decide::Shelf::Downloads: break;
    }
    return place(QStandardPaths::DownloadLocation);
}

void Arrivals::tidy()
{
    static const QRegularExpression half(u"^\\.[0-9a-f]{16}\\.part$"_s);
    for (const auto shelf : {decide::Shelf::Pictures, decide::Shelf::Videos, decide::Shelf::Downloads}) {
        QDir folder(folderFor(shelf));
        for (const QString &name : folder.entryList(QDir::Files | QDir::Hidden))
            if (half.match(name).hasMatch())
                folder.remove(name);
    }
}

QString Arrivals::begin(const QString &name, qint64 size)
{
    drop();
    m_name = decide::safeName(name);
    m_folder = folderFor(decide::shelfFor(m_name));
    m_size = size;
    m_got = 0;
    if (size < 0 || !QDir().mkpath(m_folder))
        return say("The TV could not make a place for it.");
    if (room(m_folder) - leaveFree - s_ahead < size)
        return say("There is not enough room on the TV.");
    m_file = std::make_unique<QFile>(m_folder + u"/."_s + QString::fromLatin1(Seal::random(8).toHex()) + u".part"_s);
    if (!m_file->open(QFile::WriteOnly | QFile::NewOnly)) {
        m_file.reset();
        return say("The TV could not make a place for it.");
    }
    s_ahead += size;
    return {};
}

QString Arrivals::take(const QByteArray &part)
{
    if (!m_file)
        return say("The TV was not expecting this.");
    // Something else may have filled it in the meantime, like an app that is being added.
    if (room(m_folder) - part.size() < leaveFree) {
        drop();
        return say("There is not enough room on the TV.");
    }
    if (m_got + part.size() > m_size || m_file->write(part) != part.size()) {
        drop();
        return say("It could not be written down on the TV.");
    }
    m_got += part.size();
    s_ahead -= part.size();
    return {};
}

int Arrivals::handle()
{
    return isWhole() && m_file->flush() ? ::fcntl(m_file->handle(), F_DUPFD_CLOEXEC, 0) : -1;
}

QString Arrivals::keep()
{
    if (!isWhole() || !m_file->flush()) {
        drop();
        return say("It could not be written down on the TV.");
    }
    m_file->close();
    // Qt does not replace a file that is there.
    for (int again = 1; again < 10000; ++again) {
        const QString place = m_folder + u'/' + decide::another(m_name, again);
        if (QFile::exists(place) || !m_file->rename(place))
            continue;
        if (!toDisk(m_folder))
            break;
        m_place = place;
        m_file.reset();
        return {};
    }
    drop();
    return say("It could not be written down on the TV.");
}

void Arrivals::drop()
{
    if (m_file) {
        s_ahead -= m_size - m_got;
        m_file->remove();
    }
    m_file.reset();
}
