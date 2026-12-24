#include "board.h"
#include <QTextBoundaryFinder>

using namespace Qt::StringLiterals;

// An application answers a while after it was told to type. Until then what it says is old.
static constexpr int settles = 120;

static int length(const QString &text)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    int count = 0;
    while (finder.toNextBoundary() > 0)
        ++count;
    return count;
}

void Board::setLayouts(const QList<Layout> &layouts, const Layout &shared)
{
    const QString was = language();
    m_layouts = layouts;
    m_shared = shared;
    m_language = 0;
    setLanguage(was);
    show(pageFor(m_wants.field));
}

void Board::setLanguage(const QString &id)
{
    for (int i = 0; i < m_layouts.size(); ++i)
        if (m_layouts[i].id == id)
            m_language = i;
    place();
}

void Board::setSize(double width, double keysWide, double head, double rowHeight)
{
    m_width = width;
    m_keysWide = keysWide;
    m_head = head;
    m_rowHeight = rowHeight;
    m_fingers.clear();
    place();
}

void Board::begin(const Wants &wants)
{
    m_fingers.clear();
    m_before = {};
    m_around.reset();
    m_said = 0;
    m_told = false;
    m_left = m_right = -1;
    m_typed = m_spaced = m_shiftTapped = -10000;
    m_wants = wants;
    m_shift = Off;
    recase();
    show(pageFor(wants.field));
}

void Board::setWants(const Wants &wants)
{
    if (wants == m_wants)
        return;
    const bool other = wants.field != m_wants.field;
    m_wants = wants;
    if (other)
        show(pageFor(wants.field));
    recase();
}

void Board::setAround(const QString &before, const QString &after, qint64 now)
{
    // GTK repeats what it said when a key changed its text, and says the new thing with the next
    // letter only. What is no news is not listened to.
    const size_t said = qHashMulti(0, before, after);
    if (std::exchange(m_said, said) == said && m_typed >= 0)
        return;
    m_around = {Before::of(before), length(before), length(after)};
    m_told |= !before.isEmpty() || !after.isEmpty();
    if (now - m_typed > settles)
        tick(now);
}

void Board::show(const QString &page)
{
    m_page = page;
    place();
}

void Board::place()
{
    m_keys.clear();
    if (!m_layouts.isEmpty())
        m_keys = placed(rowsFor(m_layouts[m_language], m_shared, m_page, m_wants.field, m_layouts.size() > 1),
                        (m_width - m_keysWide) / 2, m_head, m_keysWide, m_rowHeight);
}

void Board::recase()
{
    if (m_shift != Locked)
        m_shift = m_before.capital(m_wants) ? Auto : Off;
}

void Board::type(const QString &text, qint64 now)
{
    if (text == " "_L1 && m_told && m_before.is() == Before::Gap && now - m_spaced < doubleSpace && m_wants.field == Field::Text && !m_wants.secret) {
        m_acts << Act{Act::Swap, u". "_s};
        m_before = Before(Before::Between);
    } else {
        m_acts << Act{Act::Type, text};
        m_before.typed(text);
    }
    if (text == " "_L1)
        m_spaced = now;
    m_typed = now;
    if (m_left >= 0)
        m_left += length(text);
    // With shift held down all of them are capitals.
    for (Finger &finger : m_fingers)
        if (finger.key.kind == Key::Shift) {
            finger.used = true;
            return;
        }
    recase();
}

void Board::finish(Finger finger, qint64 now)
{
    const Key &key = finger.key;
    switch (key.kind) {
    case Key::Letter:
        type(finger.choices.isEmpty() ? cased(key.lower, key.upper) : finger.choices[finger.chosen], now);
        break;
    case Key::Space:
        if (finger.slides)
            break;
        type(u" "_s, now);
        if (m_page != pageFor(m_wants.field))
            show(pageFor(m_wants.field));
        break;
    case Key::Shift:
        if (finger.used) {
            m_shift = Off;
            recase();
        }
        break;
    case Key::Enter:
        m_acts << Act{Act::Enter};
        m_before.typed(u"\n"_s);
        m_typed = now;
        m_left = m_right = -1;
        recase();
        break;
    case Key::Page:
        show(key.page);
        break;
    case Key::Globe:
        m_language = (m_language + 1) % m_layouts.size();
        place();
        break;
    case Key::Hide:
        m_acts << Act{Act::Hide};
        break;
    case Key::Delete: // did its work while it was down
    case Key::Gap:
        break;
    }
}

void Board::press(Finger &finger, QPointF at, qint64 now)
{
    finger.index = keyAt(m_keys, at);
    finger.at = finger.from = at;
    finger.since = now;
    finger.choices.clear();
    finger.key = {};
    if (finger.index >= 0)
        finger.key = m_keys[finger.index];
    else
        finger.key.kind = Key::Gap;
}

void Board::down(int id, QPointF at, qint64 now)
{
    // Whoever types fast has the next finger down before the last one is up. That one is done.
    for (const int other : m_fingers.keys())
        if (m_fingers[other].key.kind != Key::Shift || other == id)
            finish(m_fingers.take(other), now);

    Finger finger;
    press(finger, at, now);
    if (finger.key.kind == Key::Gap)
        return;
    if (finger.key.kind == Key::Shift) {
        if (m_shift != Locked && now - m_shiftTapped < doubleTap) {
            m_shift = Locked;
        } else {
            m_shiftTapped = m_shift == Locked ? -10000 : now;
            m_shift = m_shift == Off ? Once : Off;
        }
    } else if (finger.key.kind == Key::Delete) {
        m_acts << Act{Act::Delete};
        m_before = Before(Before::Other);
        m_typed = now;
        m_left = -1;
        recase();
        finger.next = now + repeatAfter;
        finger.wait = slowest;
    }
    m_fingers[id] = finger;
}

void Board::slideTo(Finger &finger)
{
    const double all = finger.at.x() - finger.from.x();
    while (qAbs(all - finger.moved) >= step) {
        const bool right = all > finger.moved;
        finger.moved += right ? step : -step;
        // At the end of a field an arrow key may lead out of it. A text of several lines goes on.
        int &room = right ? m_right : m_left, &other = right ? m_left : m_right;
        if (!m_wants.lines && room == 0)
            continue;
        if (room > 0) {
            --room;
            ++other;
        }
        m_acts << Act{right ? Act::Right : Act::Left};
    }
}

void Board::move(int id, QPointF at, qint64 now)
{
    const auto found = m_fingers.find(id);
    if (found == m_fingers.end())
        return;
    Finger &finger = *found;
    finger.at = at;
    if (!finger.choices.isEmpty()) {
        finger.chosen = qBound(0, int((at.x() - finger.left) / finger.each), int(finger.choices.size()) - 1);
        return;
    }
    if (finger.key.kind == Key::Space) {
        if (!finger.slides && qAbs(at.x() - finger.from.x()) > slide) {
            finger.slides = true;
            finger.from = at;
        }
        if (finger.slides)
            slideTo(finger);
        return;
    }
    if (finger.key.kind == Key::Shift || finger.key.place.adjusted(-slip / 2, -slip / 2, slip / 2, slip / 2).contains(at))
        return;
    // Away from its key. Onto another letter it means that one, anywhere else nothing.
    const int index = keyAt(m_keys, at);
    if (finger.key.kind == Key::Letter && index >= 0 && m_keys[index].kind == Key::Letter)
        press(finger, at, now);
    else
        m_fingers.erase(found);
}

void Board::up(int id, qint64 now)
{
    if (m_fingers.contains(id))
        finish(m_fingers.take(id), now);
}

void Board::cancel()
{
    m_fingers.clear();
    recase();
}

void Board::offer(Finger &finger)
{
    const Key &key = finger.key;
    finger.choices = m_shift == Off ? key.more : key.moreUpper;
    if (finger.choices.isEmpty())
        return;
    // The first is above the finger, and the others go to the side that has room for them.
    finger.each = qMin(choiceWide, (m_width - 8) / finger.choices.size());
    const double all = finger.choices.size() * finger.each, middle = key.place.center().x() - finger.each / 2;
    if (middle + all > m_width - 4 && key.place.center().x() > m_width / 2) {
        std::reverse(finger.choices.begin(), finger.choices.end());
        finger.chosen = finger.choices.size() - 1;
        finger.left = qMax(4.0, qMin(middle + finger.each, m_width - 4) - all);
    } else {
        finger.chosen = 0;
        finger.left = qMax(4.0, qMin(middle, m_width - 4 - all));
    }
}

void Board::tick(qint64 now)
{
    for (Finger &finger : m_fingers) {
        if (finger.key.kind == Key::Delete) {
            while (now >= finger.next) {
                m_acts << Act{Act::Delete};
                finger.next += int(finger.wait);
                finger.wait = qMax(double(fastest), finger.wait * 0.9);
                m_typed = now;
            }
        } else if (now - finger.since >= holdAfter) {
            if (finger.key.kind == Key::Letter && finger.choices.isEmpty()) {
                offer(finger);
            } else if (finger.key.kind == Key::Space && !finger.slides) {
                finger.slides = true;
                finger.from = finger.at;
            }
        }
    }
    if (m_around && now - m_typed > settles) {
        const Around around = *std::exchange(m_around, std::nullopt);
        // Nothing around the cursor is what an application says that never says anything. It is
        // believed before anything was typed, and from one that has said something.
        if (!m_told && m_typed >= 0)
            return;
        m_left = m_told ? around.left : -1;
        m_right = m_told ? around.right : -1;
        if (around.before != m_before) {
            m_before = around.before;
            recase();
        }
    }
}

QList<int> Board::pressed() const
{
    QList<int> all;
    for (const Finger &finger : m_fingers)
        if (finger.index < m_keys.size() && m_keys[finger.index] == finger.key)
            all << finger.index;
    return all;
}

int Board::bubble() const
{
    for (const Finger &finger : m_fingers)
        if (finger.key.kind == Key::Letter && finger.choices.isEmpty() && !m_wants.secret)
            return finger.index;
    return -1;
}

Board::Choices Board::choices() const
{
    for (const Finger &finger : m_fingers)
        if (!finger.choices.isEmpty())
            return {finger.choices, finger.chosen, QRectF(finger.left, finger.key.place.top(), finger.choices.size() * finger.each, 0)};
    return {};
}

bool Board::sliding() const
{
    return std::any_of(m_fingers.begin(), m_fingers.end(), [](const Finger &finger) { return finger.slides; });
}
