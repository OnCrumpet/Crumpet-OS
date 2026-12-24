#include "place.h"
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace place {

static const std::array<std::pair<QLatin1StringView, Shelf>, 7> words = {{{"pictures"_L1, Shelf::Pictures}, {"videos"_L1, Shelf::Videos}, {"music"_L1, Shelf::Music},
    {"documents"_L1, Shelf::Documents}, {"downloads"_L1, Shelf::Downloads}, {"desktop"_L1, Shelf::Desktop}, {"contacts"_L1, Shelf::Contacts}}};

std::optional<Shelf> shelfOf(const QString &word)
{
    for (const auto &[name, shelf] : words)
        if (word == name)
            return shelf;
    return {};
}

QString wordFor(Shelf shelf)
{
    for (const auto &[name, one] : words)
        if (one == shelf)
            return name;
    return {};
}

bool isOpen(const QString &folder)
{
    const QString place = QFileInfo(folder).canonicalFilePath(), home = QDir::home().canonicalPath();
    if (place.isEmpty() || home.isEmpty() || place == home || place == "/"_L1 || home.startsWith(place + u'/'))
        return false;
    return !place.startsWith(home + "/."_L1);
}

QString folderOf(Shelf shelf)
{
    // Whoever deletes one of these folders gets the whole home folder in its place: so do the
    // programs that look after them (xdg-user-dirs). Then it is made again.
    const auto own = [](QStandardPaths::StandardLocation where, QLatin1StringView name) {
        const QString place = QStandardPaths::writableLocation(where);
        return QFileInfo::exists(place) && !isOpen(place) ? QDir::homePath() + u'/' + name : place;
    };
    switch (shelf) {
    case Shelf::Pictures: return own(QStandardPaths::PicturesLocation, "Pictures"_L1);
    case Shelf::Videos: return own(QStandardPaths::MoviesLocation, "Videos"_L1);
    case Shelf::Music: return own(QStandardPaths::MusicLocation, "Music"_L1);
    case Shelf::Downloads: return own(QStandardPaths::DownloadLocation, "Downloads"_L1);
    case Shelf::Contacts: return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/kpeoplevcard"_s;
    case Shelf::Desktop:
        // A TV and a phone show no such folder, and nobody would find it there.
        if (const QString desktop = own(QStandardPaths::DesktopLocation, "Desktop"_L1); QFileInfo(desktop).isDir())
            return desktop;
        return folderOf(Shelf::Documents) + u"/Desktop"_s;
    case Shelf::Documents: break;
    }
    return own(QStandardPaths::DocumentsLocation, "Documents"_L1);
}

static QString safeName(const QString &name)
{
    QString safe;
    for (const char32_t c : name.toUcs4()) {
        // What turns the direction of writing around could make "gpj.exe" look like "exe.jpg".
        const bool turns = c == 0x200e || c == 0x200f || c == 0x061c || (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069);
        const auto kind = QChar::category(c);
        if (!turns && kind != QChar::Other_Control && kind != QChar::Other_Surrogate && kind != QChar::Separator_Line && kind != QChar::Separator_Paragraph)
            safe += QString::fromUcs4(&c, 1);
    }
    safe = safe.trimmed();
    if (safe == "."_L1 || safe == ".."_L1)
        return {};
    // A file system takes 255 bytes. Some are left for a number.
    const QString suffix = QFileInfo(safe).suffix();
    const QString ending = suffix.isEmpty() || suffix.toUtf8().size() > 16 || suffix.size() + 1 >= safe.size() ? QString() : u'.' + suffix;
    QString stem = safe.chopped(ending.size());
    while ((stem + ending).toUtf8().size() > 240)
        stem.chop(stem.size() > 1 && stem.back().isLowSurrogate() ? 2 : 1);
    return stem + ending;
}

std::optional<QString> safePath(const QString &path)
{
    QStringList parts;
    // Macs write "é" as two characters. Here it would be another name than the same one typed.
    for (const QString &part : path.normalized(QString::NormalizationForm_C).split(u'/')) {
        QString safe = safeName(part);
        while (parts.isEmpty() && safe.startsWith(u'.'))
            safe = safe.sliced(1).trimmed();
        if (safe.isEmpty())
            return {};
        parts << safe;
    }
    const QString whole = parts.join(u'/');
    if (parts.size() > 60 || whole.toUtf8().size() > 3000)
        return {};
    return whole;
}

QString another(const QString &name, int again)
{
    if (again < 2)
        return name;
    const qsizetype dot = name.lastIndexOf(u'.');
    const QString ending = dot > 0 ? name.sliced(dot) : QString();
    return u"%1 (%2)%3"_s.arg(name.chopped(ending.size()), QString::number(again), ending);
}

QList<QByteArray> cards(const QByteArray &file)
{
    QList<QByteArray> cards;
    QByteArray card;
    int depth = 0; // An old kind of card can hold another one, for an assistant.
    for (qsizetype at = 0; at < file.size();) {
        const qsizetype end = file.indexOf('\n', at);
        const QByteArrayView line(file.constData() + at, (end < 0 ? file.size() : end + 1) - at);
        at += line.size();
        QByteArray word = line.first(std::min<qsizetype>(line.size(), 32)).trimmed().toByteArray().toUpper();
        if (word.startsWith("\xef\xbb\xbf"))
            word.remove(0, 3);
        const bool begins = word == "BEGIN:VCARD";
        if (begins && ++depth == 1)
            card = "BEGIN:VCARD\r\n";
        else if (depth)
            card += line;
        if (depth && word == "END:VCARD" && --depth == 0) {
            if (!card.endsWith('\n'))
                card += "\r\n";
            cards << std::exchange(card, {});
        }
    }
    return cards;
}

}
