// Which keys there are and where they are: read from plain files that people can change.
#pragma once
#include <QHash>
#include <QList>
#include <QRectF>
#include <QStringList>

struct Key {
    enum Kind { Letter, Space, Shift, Delete, Enter, Page, Globe, Hide, Emoji, Group, Gap };
    Kind kind = Letter;
    QString lower, upper;       ///< what it types, or for the others what it says
    QString page;               ///< where a Page key leads, and what a Group key shows
    QStringList more, moreUpper; ///< what holding it offers
    double wide = 1;
    QRectF place;
    bool operator==(const Key &) const = default;
};
using Rows = QList<QList<Key>>;

/// What a text field is for, as far as the keys depend on it.
enum class Field { Text, Name, Email, Url, Password, Terminal, Digits, Number, Phone, Date };

struct Layout {
    QString id, name, brief;
    QHash<QString, Rows> pages;
    QHash<QString, QStringList> more;

    /// Reads a layout file. Nothing, and `wrong` says why, if it can't be used.
    static Layout read(const QString &id, const QString &text, QString *wrong = nullptr);
    bool isEmpty() const { return pages.isEmpty(); }
};

/// The page that a field starts on. Only those with letters lead to others.
QString pageFor(Field field);

/// One page of a layout with the keys that this field needs. `shared` has the pages that all
/// languages use. Without `languages` there is no key to change between them, without `emoji` none for those.
Rows rowsFor(const Layout &layout, const Layout &shared, const QString &page, Field field, bool languages, bool emoji);

/// Gives every key its place, row by row from `top`. All keys of a page have the same unit of
/// width, so a shorter row stands in the middle.
QList<Key> placed(const Rows &rows, double left, double top, double width, double rowHeight);

/// The key under a finger. There is nothing between keys: the nearest in the row counts. None
/// is above the top row or a gap.
int keyAt(const QList<Key> &keys, QPointF at);
