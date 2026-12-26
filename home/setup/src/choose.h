// What the first setup offers for a language and a country, without a device to ask, so that it
// can be tested alone.
#pragma once
#include <QList>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <functional>

namespace choose {

/// The time zones of a country ("CA"), as /usr/share/zoneinfo/zone.tab lists them. Those that it
/// says hold for most of a region come first, and before them the largest cities, the one where most people live at the top.
QStringList zonesOf(const QString &zoneTab, const QString &country);

/// "America/Argentina/Buenos_Aires" as people write it in a language: "Buenos Aires".
QString cityOf(const QString &zone, const QString &language);

struct Keyboard {
    QString layouts; ///< by their XKB names, "us,ru" when there are two, "ch(fr)" with a variant
    QString options;
    bool operator==(const Keyboard &) const = default;
};
/// What is printed on most keyboards sold there. Where the letters are not Latin, a second one
/// with Latin letters comes first, or nobody could type an address or a password.
Keyboard keyboardFor(const QString &language, const QString &country);
/// Those to offer first, the most likely one at the top: what is sold in the country, also to who
/// uses another language there, then what the language is mostly written on, then the American one.
/// `used` is the one that is in use, and comes last if it would be in no list.
QStringList keyboardsFor(const QString &language, const QString &country, const QString &used = {});
/// The same for one that was picked by its name.
Keyboard withLatin(const QString &layout);
/// The locale for a language in a country. Few pairs exist, so otherwise it is the nearest one that is installed.
QString localeOf(const QString &language, const QString &country, const std::function<bool(const QString &)> &installed);
/// The same for a program that writes with Qt.
QLocale formatsOf(const QString &language, const QString &country, const std::function<bool(const QString &)> &installed);
/// The country behind a locale. `kept` is what was written down, as the locale can be another one's:
/// "DE en_IE.UTF-8". It counts only for the locale it was written with.
QString countryOf(const QString &locale, const QString &kept);
/// The same with what this device has kept.
QString countryKept(const QString &locale);
/// Writes it down. Gives what went wrong, or nothing.
QString keepCountry(const QString &country, const QString &locale);
/// The country of this device, without asking a service.
QString countryHere();
/// The letter that each name is found under in a list that is sorted for this language.
QStringList initials(const QStringList &names, const QString &language);
/// "DE" as it is called in a language: "Alemania".
QString countryName(const QString &country, const QString &language);
/// "us,ch(fr)" as the two lists that XKB wants: "us,ch" and ",fr". And back.
std::pair<QString, QString> apart(const QString &layouts);
QString together(const QString &layouts, const QString &variants);

/// Chinese signs for what was typed the way it sounds, in Latin letters without tones ("v" for "ü").
struct Signs {
    QStringList signs; ///< whole words first, then single signs; of each kind those used most first
    QList<int> letters; ///< for each, how many of the letters it stands for, from the start
    bool whole = false; ///< the first of them is read exactly as all of the letters, not only begun or shortened
};
/// `words` is the folder with the words (home/chinese). Without it there are only single signs.
Signs signsFor(const QString &sound, bool traditional, const QString &words = QStringLiteral("/usr/share/crumpet-home/chinese"));
/// What all of the letters are in Chinese, if they can be read as whole words or a name: "jingjuxinwen", but not "nba" or "mario". Else nothing.
QString wholeWords(const QString &sound, bool traditional, const QString &words = QStringLiteral("/usr/share/crumpet-home/chinese"));
/// Whether these letters can be Chinese sounds, the last one perhaps only begun: "zhangwe", but not "iphone".
bool isSounds(const QString &letters, bool traditional);

struct Layout {
    QString id, name;
};
/// Every layout in /usr/share/X11/xkb/rules/base.lst, by name.
QList<Layout> layoutsIn(const QString &baseList);

}
