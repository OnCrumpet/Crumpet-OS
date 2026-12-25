#include "text.h"
#include "codes.h"
#include <QStringDecoder>

namespace {

// What ISO 6937 has above 0xA0, with the euro that DVB puts in the place of the currency sign.
const char16_t latin[97] =
    u"\u00a0¡¢£€¥\u0000§¤‘“«←↑→↓"
    u"°±²³×µ¶·÷’”»¼½¾¿"
    u"\u0000\u0300\u0301\u0302\u0303\u0304\u0306\u0307\u0308\u0000\u030a\u0327\u0000\u030b\u0328\u030c"
    u"―¹®©™♪¬¦\u0000\u0000\u0000\u0000⅛⅜⅝⅞"
    u"ΩÆĐªĦ\u0000ĲĿŁØŒºÞŦŊŉ"
    u"ĸæđðħıĳŀłøœßþŧŋ\u00ad";

QString fromLatin(QByteArrayView bytes)
{
    QString out;
    char16_t accent = 0;
    for (const char c : bytes) {
        const uchar byte = uchar(c);
        const char16_t sign = byte < 0x80 ? byte : byte >= 0xa0 ? latin[byte - 0xa0] : 0;
        if (!sign)
            continue;
        // The accent comes before its letter here, and after it everywhere else.
        if (byte >= 0xc1 && byte <= 0xcf) {
            accent = sign;
            continue;
        }
        out += QChar(sign);
        if (accent)
            out += QChar(std::exchange(accent, 0));
    }
    return out.normalized(QString::NormalizationForm_C);
}

QString decoded(const char *name, QByteArrayView bytes)
{
    QStringDecoder decoder(name);
    return decoder.isValid() ? QString(decoder.decode(bytes)) : fromLatin(bytes);
}

/// Without the marks that start and end emphasis, and with a space where a line was to break.
QString plain(QString text)
{
    QString out;
    for (const QChar c : std::as_const(text)) {
        const ushort code = c.unicode();
        if (code == 0x8a || code == 0xe08a || code == '\n' || code == '\r')
            out += u' ';
        else if (code >= 0x20 && !(code >= 0x7f && code < 0xa0) && !(code >= 0xe080 && code < 0xe0a0))
            out += c;
    }
    return out.simplified();
}

QString unpacked(QByteArrayView bytes, const char *const *trees)
{
    QString out;
    qsizetype at = 0;
    const qsizetype end = bytes.size() * 8;
    const auto bit = [&] { const int is = (uchar(bytes[at / 8]) >> (7 - at % 8)) & 1; ++at; return is; };
    const auto hex = [](const char *two) { const auto one = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }; return one(two[0]) * 16 + one(two[1]); };
    int before = 0;
    while (at < end) {
        const char *tree = *trees[before] ? trees[before] : "9b9b";
        const qsizetype pairs = qsizetype(qstrlen(tree)) / 4;
        int next = 0;
        while (next < 0x80) {
            if (at >= end || next >= pairs)
                return out;
            next = hex(tree + next * 4 + (bit() ? 2 : 0));
        }
        next &= 0x7f;
        if (next == 0)
            return out;
        if (next == 0x1b) { // As it is, until a letter that has a tree.
            do {
                if (at + 8 > end)
                    return out;
                next = 0;
                for (int i = 0; i < 8; ++i)
                    next = next * 2 + bit();
                if (next == 0)
                    return out;
                if (next != 0x1b)
                    out += QChar(next);
            } while (next >= 0x80);
        } else {
            out += QChar(next);
        }
        before = next;
    }
    return out;
}

}

QString text::dvb(QByteArrayView bytes)
{
    if (bytes.isEmpty())
        return {};
    const uchar first = uchar(bytes[0]);
    if (first >= 0x20) {
        // 0x8a breaks the line, and ISO 6937 has no sign there.
        QByteArray spaced = bytes.toByteArray();
        return plain(fromLatin(spaced.replace('\x8a', ' ')));
    }
    const auto iso = [](int part) { return QByteArray("ISO-8859-") + QByteArray::number(part); };
    if (first <= 0x0b)
        return plain(decoded(iso(first + 4).constData(), bytes.sliced(1)));
    switch (first) {
    case 0x10:
        return bytes.size() < 3 ? QString() : plain(decoded(iso(uchar(bytes[2])).constData(), bytes.sliced(3)));
    case 0x11:
        return plain(QString(QStringDecoder(QStringDecoder::Utf16BE)(bytes.sliced(1))));
    case 0x12:
        return plain(decoded("EUC-KR", bytes.sliced(1)));
    case 0x13:
        return plain(decoded("GB18030", bytes.sliced(1)));
    case 0x14:
        return plain(decoded("Big5", bytes.sliced(1)));
    case 0x15:
        return plain(QString::fromUtf8(bytes.sliced(1)));
    default:
        return {};
    }
}

QString text::atsc(QByteArrayView bytes)
{
    // number of languages; each: three letters, number of parts; each: packed how, mode, length, bytes
    if (bytes.size() < 5 || !bytes[0])
        return {};
    QString out;
    qsizetype at = 5;
    for (int parts = uchar(bytes[4]); parts > 0 && at + 3 <= bytes.size(); --parts) {
        const int packed = uchar(bytes[at]), mode = uchar(bytes[at + 1]), length = uchar(bytes[at + 2]);
        at += 3;
        if (at + length > bytes.size())
            break;
        const QByteArrayView part = bytes.sliced(at, length);
        at += length;
        if (packed == 1 || packed == 2) {
            out += unpacked(part, packed == 1 ? titleCodes : aboutCodes);
        } else if (packed == 0 && mode == 0x3f) {
            out += QString(QStringDecoder(QStringDecoder::Utf16BE)(part));
        } else if (packed == 0 && mode <= 0x33) {
            for (const char c : part)
                out += QChar(mode << 8 | uchar(c));
        }
    }
    return plain(out);
}
