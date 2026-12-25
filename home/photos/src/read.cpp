#include "read.h"
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace reading {

static const QSet<QString> photos = {u"jpg"_s, u"jpeg"_s, u"jpe"_s, u"png"_s, u"gif"_s, u"webp"_s, u"bmp"_s, u"heic"_s, u"heif"_s,
    u"avif"_s, u"jxl"_s, u"tif"_s, u"tiff"_s};
static const QSet<QString> raws = {u"dng"_s, u"cr2"_s, u"cr3"_s, u"nef"_s, u"arw"_s, u"orf"_s, u"rw2"_s, u"raf"_s, u"pef"_s, u"srw"_s};
static const QSet<QString> videos = {u"mp4"_s, u"m4v"_s, u"mov"_s, u"mkv"_s, u"webm"_s, u"avi"_s, u"3gp"_s, u"3g2"_s, u"mts"_s,
    u"m2ts"_s, u"mpg"_s, u"mpeg"_s, u"wmv"_s, u"vob"_s, u"mod"_s};

static QString ending(const QString &name)
{
    const qsizetype dot = name.lastIndexOf(u'.');
    return dot < 1 ? QString() : name.mid(dot + 1).toLower();
}

Kind kindOf(const QString &name)
{
    // Macs put a file "._IMG_1.jpg" beside each photo on a stick. It is no photo.
    if (name.startsWith(u'.'))
        return Kind::Nothing;
    const QString end = ending(name);
    return photos.contains(end) || raws.contains(end) ? Kind::Photo : videos.contains(end) ? Kind::Video : Kind::Nothing;
}

bool skipFolder(const QString &name, const QString &folder)
{
    static const QSet<QString> anywhere = {u"$RECYCLE.BIN"_s, u"System Volume Information"_s, u"lost+found"_s, u"node_modules"_s};
    static const QSet<QString> whole = {u"Android/data"_s, u"Android/obb"_s};
    return name.startsWith(u'.') || anywhere.contains(name) || whole.contains(folder);
}

QList<Item> withoutTwins(const QList<Item> &items)
{
    const auto stem = [](const Item &item) { return item.path.left(item.path.lastIndexOf(u'.')).toLower(); };
    QSet<QString> finished;
    for (const Item &item : items)
        if (!item.video && !raws.contains(ending(item.path)))
            finished.insert(stem(item));
    QList<Item> kept;
    for (const Item &item : items) {
        // A live photo's film is three seconds long. A larger one is a video someone made.
        const bool live = item.video && ending(item.path) == "mov"_L1 && item.size < 12'000'000;
        if ((live || raws.contains(ending(item.path))) && finished.contains(stem(item)))
            continue;
        kept << item;
    }
    return kept;
}

static bool possible(const QDateTime &date)
{
    return date.isValid() && date.date().year() >= 1985 && date < QDateTime::currentDateTime().addDays(2);
}

/// TIFF is a list of numbered entries, wherever a photo has it. Null if this is not one.
static QDateTime dateInTiff(QByteArrayView tiff)
{
    const bool little = tiff.startsWith("II");
    if (tiff.size() < 8 || (!little && !tiff.startsWith("MM")))
        return {};
    const auto number = [&](qint64 from, int bytes) -> qint64 {
        if (from < 0 || from + bytes > tiff.size())
            return -1;
        const char *p = tiff.data() + from;
        if (bytes == 2)
            return little ? qFromLittleEndian<quint16>(p) : qFromBigEndian<quint16>(p);
        return little ? qFromLittleEndian<quint32>(p) : qFromBigEndian<quint32>(p);
    };
    QByteArray taken, changed;
    const auto directory = [&](qint64 from) {
        const qint64 entries = number(from, 2);
        qint64 next = -1;
        for (qint64 i = 0; i < entries; ++i) {
            const qint64 entry = from + 2 + i * 12, tag = number(entry, 2);
            if (tag < 0)
                break;
            const qint64 value = number(entry + 8, 4);
            if (tag == 0x8769)
                next = value;
            else if ((tag == 0x9003 || tag == 0x0132) && value >= 0 && value + 19 <= tiff.size())
                (tag == 0x9003 ? taken : changed) = tiff.sliced(value, 19).toByteArray();
        }
        return next;
    };
    if (const qint64 inner = directory(number(4, 4)); inner > 0)
        directory(inner);
    for (const QByteArray &text : {taken, changed})
        if (const auto date = QDateTime::fromString(QString::fromLatin1(text), u"yyyy:MM:dd HH:mm:ss"_s); possible(date))
            return date;
    return {};
}

bool isBoxes(QByteArrayView start)
{
    return start.size() > 8 && start.sliced(4).startsWith("ftyp");
}

QDateTime dateInPhoto(QByteArrayView start)
{
    // The same block is in JPEG, HEIC and raw files. In a JPEG it comes after a word. In a HEIC it
    // often does not, and could be anywhere.
    static constexpr QByteArrayView word("Exif\0\0", 6), little("II*\0", 4), big("MM\0*", 4);
    if (start.startsWith(little) || start.startsWith(big))
        return dateInTiff(start);
    const auto after = [&](QByteArrayView mark, qsizetype skip) {
        for (qsizetype at = start.indexOf(mark); at >= 0; at = start.indexOf(mark, at + 1))
            if (const auto date = dateInTiff(start.sliced(at + skip)); date.isValid())
                return date;
        return QDateTime();
    };
    QDateTime date = after(word, word.size());
    for (const QByteArrayView mark : {little, big})
        if (!date.isValid() && isBoxes(start))
            date = after(mark, 0);
    return date;
}

QDateTime dateInVideo(QIODevice *file)
{
    // Boxes in boxes, each with its size and a name of four letters.
    qint64 at = 0, end = file->size();
    for (int boxes = 0; boxes < 200 && at + 8 <= end; ++boxes) {
        if (!file->seek(at))
            break;
        const QByteArray head = file->read(32);
        if (head.size() < 16)
            break;
        qint64 size = qFromBigEndian<quint32>(head.constData()), skip = 8;
        const QByteArrayView name = QByteArrayView(head).sliced(4, 4);
        if (size == 1)
            size = qFromBigEndian<qint64>(head.constData() + 8), skip = 16;
        else if (size == 0)
            size = end - at;
        if (size < skip || size > end - at)
            break;
        if (name == "moov") {
            end = at + size;
            at += skip;
            continue;
        }
        if (name == "mvhd" && head.size() >= int(skip) + 12) {
            const char *p = head.constData() + skip;
            const qint64 seconds = *p == 1 ? qFromBigEndian<qint64>(p + 4) : qFromBigEndian<quint32>(p + 4);
            constexpr qint64 from1904 = 2082844800;
            if (seconds < from1904 || seconds > from1904 * 3)
                return {};
            const auto date = QDateTime::fromSecsSinceEpoch(seconds - from1904);
            return possible(date) ? date : QDateTime();
        }
        at += size;
    }
    return {};
}

QDateTime dateInName(const QString &name)
{
    static const QRegularExpression pattern(
        uR"((?<!\d)(19[89]\d|20\d\d)([-_.]?)(0[1-9]|1[0-2])\2(0[1-9]|[12]\d|3[01])(?:[-_ T.]{1,2}(?:at )?([01]\d|2[0-3])[-_.:]?([0-5]\d)[-_.:]?([0-5]\d)\d{0,3})?(?!\d))"_s);
    const auto found = pattern.match(name);
    if (!found.hasMatch())
        return {};
    const QDate day(found.capturedView(1).toInt(), found.capturedView(3).toInt(), found.capturedView(4).toInt());
    // Without a time, noon: it is right for most, and never on the wrong day.
    const QTime time = found.hasCaptured(5) ? QTime(found.capturedView(5).toInt(), found.capturedView(6).toInt(), found.capturedView(7).toInt()) : QTime(12, 0);
    const QDateTime date(day, time);
    return possible(date) ? date : QDateTime();
}

QString titleOf(const QString &name, const QString &when)
{
    const qsizetype dot = name.lastIndexOf(u'.');
    const QString title = dot > 0 ? name.left(dot) : name;
    if (when.isEmpty())
        return title;
    // What is left without the words that programs use says whether a person wrote something.
    static const QRegularExpression made(uR"((?<!\p{L})(?:IMG_E|C?IMG|VID|MVI|MOV|_?DSC[NF]?|PXL|GOPR|G[HXPL]|DJI|SAM|HPIM|PICT|MAH|WA|P|C|TS|MP|AT|VIDEO|WHATSAPP|SIGNAL|TELEGRAM|SCREEN[ _-]?RECORD(?:ING|ER)?|RPREPLAY[_ ]?FINAL)(?!\p{L}))"_s, QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression code(u"^[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}$"_s, QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression letter(u"\\p{L}"_s), digit(u"\\d"_s), number(u"\\d{5}|^\\d{3}[-_]\\d{4}$"_s);
    if (code.match(title).hasMatch())
        return when;
    QString rest = title;
    rest.remove(made);
    if (rest.contains(letter))
        return title;
    // Without a letter it can still be a person's: "24.12.1994", or "1994-1996".
    const bool numbered = rest != title && title.count(digit) >= 3;
    return numbered || number.match(title).hasMatch() || dateInName(title).isValid() ? when : title;
}

QList<Album> albumsOf(const QList<Item> &items, const QString &everything, const QString &loose, const QString &camera)
{
    static const QRegularExpression byCamera(u"^(.*/)?DCIM(/(Camera|\\d{3}[^/]*))?$"_s, QRegularExpression::CaseInsensitiveOption);
    QHash<QString, Album> found;
    for (const Item &item : items) {
        // Cameras start a new folder every thousand photos. No one thinks of those as albums.
        QString folder = item.folder;
        const bool fromCamera = byCamera.match(folder).hasMatch();
        if (fromCamera)
            folder = folder.left(folder.toUpper().lastIndexOf("DCIM"_L1) + 4);
        Album &album = found[folder];
        if (album.items.isEmpty()) {
            album.folder = folder;
            album.name = fromCamera ? camera : folder.isEmpty() ? loose : folder.section(u'/', -1);
        }
        album.items << item;
    }
    QList<Album> list = found.values();
    if (list.size() > 1)
        list << Album{u"*"_s, everything, {}, items};
    QHash<QString, int> names;
    for (Album &album : list) {
        ++names[album.name.toLower()];
        std::sort(album.items.begin(), album.items.end(), [](const Item &a, const Item &b) { return a.date != b.date ? a.date > b.date : a.path > b.path; });
    }
    for (Album &album : list)
        if (album.folder != "*"_L1 && names[album.name.toLower()] > 1)
            album.about = album.folder.section(u'/', 0, -2);
    std::sort(list.begin(), list.end(), [](const Album &a, const Album &b) {
        if ((a.folder == "*"_L1) != (b.folder == "*"_L1))
            return a.folder == "*"_L1;
        const qint64 newestA = a.items.first().date, newestB = b.items.first().date;
        return newestA != newestB ? newestA > newestB : a.folder < b.folder;
    });
    return list;
}

/// A month by itself, as each language writes it.
static QString monthOf(const QDate &day, const QLocale &locale)
{
    switch (locale.language()) {
    case QLocale::Chinese:
    case QLocale::Japanese:
        return locale.toString(day, u"yyyy年M月"_s);
    case QLocale::Korean:
        return locale.toString(day, u"yyyy년 M월"_s);
    default:
        break;
    }
    const bool of = locale.language() == QLocale::Spanish || locale.language() == QLocale::Portuguese;
    QString month = locale.standaloneMonthName(day.month());
    month = locale.toUpper(month.left(1)) + month.mid(1);
    return month + (of ? u" de "_s : u" "_s) + locale.toString(day, u"yyyy"_s);
}

QList<Row> rowsOf(const QList<Item> &items, int columns, const QLocale &locale)
{
    QList<Row> rows;
    int month = 0;
    for (int i = 0; i < items.size(); ++i) {
        const QDate day = QDateTime::fromMSecsSinceEpoch(items[i].date).date();
        if (const int now = day.year() * 12 + day.month(); now != month) {
            month = now;
            rows << Row{monthOf(day, locale), i, 0} << Row{{}, i, 0};
        } else if (rows.last().count == columns) {
            rows << Row{{}, i, 0};
        }
        ++rows.last().count;
    }
    return rows;
}

}
