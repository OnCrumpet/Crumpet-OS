// Podcasts: the list of them that the Crumpet apps share (https://github.com/OnCrumpet/Crumpet-Lists), and a show's
// own feed with its episodes. Strangers wrote all of it, so nothing in it is believed. It knows no network and no
// screen, and tests/shows.cpp tests it.
#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

namespace shows {

struct Show {
    QString feed = {};     // Where its episodes are, and what tells it from every other
    QString name = {}, by = {}, about = {}, cover = {};
    QString language = {}; // Two letters
    QString kinds = {};    // Letters, see kinds()
    bool grown = false;    // Its makers say that it is not for children
    bool operator==(const Show &) const = default;
};

struct Episode {
    QString id = {};       // What its show calls it
    QString name = {}, about = {}, address = {}, cover = {};
    qint64 day = 0;        // When it came out, in seconds since 1970, or 0
    int length = 0;        // In seconds, as far as the show says
    bool grown = false;
};

struct Feed {
    Show show = {};
    QString about = {};    // All that it says of itself
    bool inOrder = false;  // It tells one story, from the first episode on
    QList<Episode> episodes = {}; // The newest first
};

/// What shows are about: the letters that the list has for it, in the order for the screen.
const QString &kinds();

/// The whole list. It has some 50,000 shows, so they stay packed together, and are taken out when they are looked at.
class List
{
public:
    /// From the file as it comes, packed with gzip. Empty if it is none, or is not whole.
    static List read(const QByteArray &packed);
    qsizetype size() const { return m_lines.size(); }
    Show at(int index) const;
    /// Whether that one is read from FEED. Quick, to look through all of them.
    bool isOf(int index, const QString &feed) const;
    /// Where that one is, or -1
    int find(const QString &feed) const;
    /// Those of these feeds that are marked as not for children. One look through the list for all.
    QStringList grownOf(const QStringList &feeds) const;
    /// Which shows there are of a KIND and in a LANGUAGE, each "" for all. The best known come first.
    QList<int> of(const QString &kind, const QString &language, bool grown) const;
    /// Which have all these words in their name or their makers'. The nearest first, and then those in LANGUAGE.
    QList<int> named(const QString &words, const QString &language, bool grown) const;
    /// The languages, the one with the most shows first.
    const QStringList &languages() const { return m_languages; }
private:
    struct Line { int start = 0, plain = 0; quint16 language = 0; bool grown = false; };
    QByteArray m_text, m_plain; // m_plain: for the search, name and makers in plain small letters, each ended by a zero
    QList<Line> m_lines;
    QStringList m_languages;
};

/// A show as its feed (RSS) tells of it. Without a name if it is no feed. ADDRESS is where it came from.
Feed readFeed(const QByteArray &xml, const QString &address);

QJsonObject pack(const Show &show);
/// Nothing without an address that may be opened.
Show unpack(const QJsonObject &from);

/// Small letters without what is above or below them, and nothing between words but a space.
QString plain(const QString &text);
/// What HTML says.
QString textOf(const QString &html, int most);
/// The same over https, or "" if it may not be opened. Nearly every server has both by now.
QString safe(const QString &address);

}
