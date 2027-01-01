#include "emoji.h"

using namespace Qt::StringLiterals;

Emoji Emoji::read(const QString &text)
{
    // Faces and people share a key, as there is no room for more.
    static const QList<std::pair<QString, QString>> signs = {
        {u"Smileys & Emotion"_s, u"faces"_s}, {u"People & Body"_s, u"faces"_s}, {u"Animals & Nature"_s, u"nature"_s}, {u"Food & Drink"_s, u"food"_s},
        {u"Travel & Places"_s, u"places"_s}, {u"Activities"_s, u"play"_s}, {u"Objects"_s, u"things"_s}, {u"Symbols"_s, u"marks"_s}, {u"Flags"_s, u"flags"_s}};
    Emoji emoji;
    Group *group = nullptr;
    QString plain; // the last one that is not about skin
    for (const QStringView line : QStringView(text).split(u'\n')) {
        if (line.startsWith("# group: "_L1)) {
            const QStringView name = line.mid(9).trimmed();
            group = nullptr;
            for (const auto &[theirs, ours] : signs)
                if (name == theirs) {
                    if (emoji.groups.isEmpty() || emoji.groups.last().sign != ours)
                        emoji.groups << Group{ours, {}};
                    group = &emoji.groups.last();
                }
            continue;
        }
        if (!group || line.startsWith(u'#') || !line.contains("; fully-qualified"_L1))
            continue;
        QString one;
        char32_t tone = 0;
        bool mixed = false;
        for (const QStringView code : line.left(line.indexOf(u';')).split(u' ', Qt::SkipEmptyParts)) {
            const char32_t c = code.toUInt(nullptr, 16);
            one += QString::fromUcs4(&c, 1);
            if (c >= 0x1F3FB && c <= 0x1F3FF) {
                mixed |= tone && tone != c;
                tone = c;
            }
        }
        if (!tone) {
            plain = one;
            group->all << one;
        } else if (!mixed && !plain.isEmpty()) { // Two people of different colours would be 25 to choose from.
            QStringList &tones = emoji.tones[plain];
            if (tones.isEmpty())
                tones << plain;
            tones << one;
        }
    }
    return emoji;
}
