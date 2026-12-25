// crumpet-radio-look: reads what songs say about themselves, with TagLib. A program of its own, started behind
// a wall (cell.cpp) without the internet: a broken file stops this one, and not the app.
//   crumpet-radio-look               takes a path on each line, as JSON, and answers each with a line of JSON
//   crumpet-radio-look picture FILE  writes the picture that is inside of a song
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include <iostream>
#include <string>
#include <taglib/audioproperties.h>
#include <taglib/fileref.h>
#include <taglib/tag.h>
#include <taglib/tpropertymap.h>
#include <taglib/tvariant.h>

static QString textOf(const TagLib::String &text) { return QString::fromStdString(text.to8Bit(true)).simplified().left(300); }

static QJsonObject about(const QByteArray &path)
{
    QJsonObject out;
    const TagLib::FileRef file(path.constData(), true, TagLib::AudioProperties::Fast);
    if (file.isNull() || !file.tag())
        return out;
    const auto put = [&](const char *name, const QString &value) { if (!value.isEmpty()) out[QLatin1StringView(name)] = value; };
    put("title", textOf(file.tag()->title()));
    put("artist", textOf(file.tag()->artist()));
    put("album", textOf(file.tag()->album()));
    out[QStringLiteral("year")] = int(file.tag()->year());
    out[QStringLiteral("number")] = int(file.tag()->track());
    const TagLib::PropertyMap more = file.properties();
    const auto first = [&](const char *name) { const auto found = more.find(name); return found == more.end() || found->second.isEmpty() ? QString() : textOf(found->second.front()); };
    put("by", first("ALBUMARTIST"));
    out[QStringLiteral("disc")] = first("DISCNUMBER").section(QLatin1Char('/'), 0, 0).toInt();
    if (file.audioProperties())
        out[QStringLiteral("length")] = file.audioProperties()->lengthInSeconds();
    if (file.complexPropertyKeys().contains("PICTURE"))
        out[QStringLiteral("picture")] = 1;
    return out;
}

int main(int argc, char **argv)
{
    if (argc == 3 && qstrcmp(argv[1], "picture") == 0) {
        const TagLib::FileRef file(argv[2], false);
        if (file.isNull())
            return 1;
        TagLib::ByteVector best;
        for (const auto &picture : file.complexProperties("PICTURE")) {
            const auto bytes = picture.value("data").toByteVector();
            // A song can have several: the front, the back, the artist.
            if (best.isEmpty() || picture.value("pictureType").toString() == "Front Cover")
                best = bytes;
        }
        return best.isEmpty() || best.size() > 30'000'000 || std::fwrite(best.data(), 1, best.size(), stdout) != best.size();
    }
    for (std::string line; std::getline(std::cin, line);) {
        const QByteArray path = QJsonDocument::fromJson(QByteArray::fromStdString(line)).array().at(0).toString().toUtf8();
        const QByteArray answer = QJsonDocument(about(path)).toJson(QJsonDocument::Compact) + '\n';
        std::fwrite(answer.constData(), 1, size_t(answer.size()), stdout);
        std::fflush(stdout);
    }
    return 0;
}
