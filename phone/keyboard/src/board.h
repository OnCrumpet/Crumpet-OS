// The keyboard without its picture: fingers go in, what is to be typed comes out.
#pragma once
#include "emoji.h"
#include "typing.h"
#include <QMap>
#include <optional>

/// One thing for the application to be told.
struct Act {
    enum What { Type, Swap /* for the last character */, Delete, Enter, Left, Right, Hide };
    What what;
    QString text = {};
    bool operator==(const Act &) const = default;
};

class Board
{
public:
    // In milliseconds, and in units of the screen.
    static constexpr int holdAfter = 350, doubleTap = 350, doubleSpace = 700, repeatAfter = 400;
    static constexpr int slowest = 100, fastest = 30;
    static constexpr double slide = 14, step = 9, slip = 22, swipe = 36, choiceWide = 40;
    enum Shift { Off, Auto, Once, Locked };

    /// The languages to go round with the globe, and the pages they share.
    void setLayouts(const QList<Layout> &layouts, const Layout &shared);
    /// Where the keys go: `head` is what is above them, for what pops up.
    void setSize(double width, double keysWide, double head, double rowHeight);
    /// `recent` are those that the person used last, newest first.
    void setEmoji(const Emoji &emoji, const QStringList &recent);
    const QStringList &recentEmoji() const { return m_recent; }
    /// The pages of the emoji that are shown, and which of them this is. None on other pages.
    struct Leaf { int at = 0, of = 0; };
    Leaf leaf() const;
    QString group() const { return QString::number(m_group); }
    /// Another text field.
    void begin(const Wants &wants);
    void setWants(const Wants &wants);
    /// What the application says is before and after the cursor.
    void setAround(const QString &before, const QString &after, qint64 now);

    void down(int finger, QPointF at, qint64 now);
    void move(int finger, QPointF at, qint64 now);
    void up(int finger, qint64 now);
    /// The fingers were taken away for something else: nothing is typed.
    void cancel();
    /// Time went by. Needed while busy().
    void tick(qint64 now);
    bool busy() const { return !m_fingers.isEmpty() || m_around; }
    QList<Act> take() { return std::exchange(m_acts, {}); }

    const QList<Key> &keys() const { return m_keys; }
    double height() const { return m_keys.isEmpty() ? 0 : m_keys.last().place.bottom(); }
    Shift shift() const { return m_shift; }
    const Wants &wants() const { return m_wants; }
    QString page() const { return m_page; }
    QString language() const { return m_layouts.isEmpty() ? QString() : m_layouts[m_language].id; }
    void setLanguage(const QString &id);
    QList<int> pressed() const;
    /// The key whose letter is shown large, or -1.
    int bubble() const;
    /// What holding a key offers, and which of them the finger is on.
    struct Choices { QStringList texts; int chosen = 0; QRectF place; };
    Choices choices() const;
    /// The space bar moves the cursor now.
    bool sliding() const;

private:
    struct Finger {
        int index = -1;
        Key key;
        QPointF from, at;
        qint64 since = 0, next = 0;
        double wait = 0;    // delete: until the next one
        double moved = 0;   // space: what the cursor already went
        bool slides = false, used = false;
        QStringList choices;
        int chosen = 0;
        double left = 0, each = 0; // of the choices
    };
    void finish(Finger finger, qint64 now);
    void type(const QString &text, qint64 now);
    void press(Finger &finger, QPointF at, qint64 now);
    void offer(Finger &finger);
    void slideTo(Finger &finger);
    void show(const QString &page);
    void place();
    bool offersEmoji() const;
    int across() const;
    const QStringList &shownEmoji() const;
    QList<Key> emojiKeys() const;
    void openEmoji(int group);
    void turn(bool onward);
    void recase();
    QString cased(const QString &lower, const QString &upper) const { return m_shift == Off ? lower : upper; }

    QList<Layout> m_layouts;
    Layout m_shared;
    int m_language = 0;
    QString m_page;
    Wants m_wants;
    QList<Key> m_keys;
    Emoji m_emoji;
    QStringList m_recent, m_recentShown; // what is shown stays in its place while fingers are at it
    int m_group = 0, m_leaf = 0;         // 0 are the recent ones
    double m_width = 0, m_keysWide = 0, m_head = 0, m_rowHeight = 0;
    QMap<int, Finger> m_fingers;
    QList<Act> m_acts;
    Shift m_shift = Off;
    qint64 m_shiftTapped = -10000, m_spaced = -10000, m_typed = -10000;
    Before m_before;
    struct Around { Before before; int left, right; };
    std::optional<Around> m_around;  // told while typing was going on
    size_t m_said = 0;               // tells whether it says something new, without keeping it
    int m_left = -1, m_right = -1;   // characters on both sides of the cursor, -1 if nobody said
    bool m_told = false;               // the application does say what is there
};
