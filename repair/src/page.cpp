#include "page.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>

using namespace std::chrono_literals;

// The same colours as the home screen and the first setup (home/ui/Look.qml).
constexpr uint32_t ground = 0x0b0d12, surface = 0x1a1f2b, accent = 0xf0a070, white = 0xf3f4f8, dim = 0xaab2c3, onLight = 0x0e1014;

void Page::speak(const std::string &language)
{
    if (m_words.speak(language))
        m_fonts.speak(m_words.language());
}

bool Page::hear(const std::string &line)
{
    const auto space = line.find(' ');
    const std::string what = line.substr(0, space), rest = space == std::string::npos ? "" : line.substr(space + 1);
    const auto tab = rest.find('\t');
    const std::string first = rest.substr(0, tab), more = tab == std::string::npos ? "" : rest.substr(tab + 1);
    if (what == "language")
        speak(rest);
    else if (what == "title")
        m_next.title = rest;
    else if (what == "text")
        m_next.text.push_back(rest);
    else if (what == "log")
        m_next.log.push_back(rest);
    else if (what == "item")
        m_next.items.push_back({first, more, "", {}});
    else if (what == "detail" && !m_next.items.empty())
        m_next.items.back().detail = rest;
    else if (what == "select")
        m_next.selected = rest;
    else if (what == "pin") {
        m_next.pin = true;
        m_next.shown = rest == "shown";
    } else if (what == "rest") {
        m_next.rest = std::max(0, std::atoi(rest.c_str()));
        m_next.button = rest.ends_with(" button");
    } else if (what == "busy") {
        m_next.busy = true;
        m_next.progress = rest.empty() ? -1 : std::clamp(std::atoi(rest.c_str()), 0, 100);
    } else if (what == "countdown" || what == "wait") {
        // "countdown 60 back<TAB>text": any press ends it. "wait": only choosing something does.
        const auto at = first.find(' ');
        m_next.end = Clock::now() + std::chrono::seconds(std::atoi(first.c_str()));
        m_next.later = at == std::string::npos ? "" : first.substr(at + 1);
        m_next.laterText = more;
        m_next.firm = what == "wait";
    } else if (what == "show") {
        // Only the progress of the same work: whoever is about to press "Cancel" stays there.
        const std::string had = m_now.busy && m_next.busy && m_focus < m_items.size() ? m_items[m_focus].id : "";
        // The phone is at an ear, and someone answers.
        const bool stays = deaf() && m_next.button;
        m_now = std::move(m_next);
        m_next = {};
        m_languages = false;
        m_waiting = false;
        m_pin.clear();
        m_scroll = 0;
        m_resting = stays;
        m_last = Clock::now();
        prepare();
        for (size_t i = 0; i < m_items.size(); ++i)
            if (m_items[i].id == (had.empty() ? m_now.selected : had))
                m_focus = i;
        return true;
    }
    return false;
}

void Page::prepare()
{
    m_items.clear();
    m_focus = 0;
    if (m_languages) {
        for (const auto &[id, name] : m_words.languages()) {
            if (id == m_words.language())
                m_focus = m_items.size();
            m_items.push_back({"language " + id, name, "", {}, true});
        }
        return;
    }
    if (m_now.pin)
        for (const char *key : {"1", "2", "3", "4", "5", "6", "7", "8", "9", "delete", "0", "ok"})
            m_items.push_back({std::string("key ") + key, key == std::string("ok") ? "OK" : key == std::string("delete") ? m_words.say("Delete") : key, "", {}, true});
    for (const Item &item : m_now.items)
        m_items.push_back({item.id, m_words.say(item.label), item.detail.empty() ? "" : m_words.say(item.detail), {}, item.detail.empty()});
    if (!m_now.pin && !m_now.busy && !m_now.firm && m_words.languages().size() > 1) {
        // In both languages, for whoever cannot read the one it is in.
        std::string label = m_words.say("Language");
        if (label != "Language")
            label += " · Language";
        m_items.push_back({"languages", label, "", {}, true});
    }
}

void Page::choose(const std::string &id)
{
    if (id == "languages") {
        m_languages = true;
        m_scroll = 0;
        prepare();
    } else if (id.starts_with("language ")) {
        speak(id.substr(9));
        m_languages = false;
        m_scroll = 0;
        prepare();
        m_answer = "language " + m_words.language();
    } else if (id == "key delete") {
        if (!m_pin.empty())
            m_pin.pop_back();
    } else if (id == "key ok") {
        if (m_pin.empty())
            return;
        m_answer = "pin " + m_pin;
        m_waiting = true;
    } else if (id.starts_with("key ")) {
        if (m_pin.size() < 64)
            m_pin += id.substr(4);
    } else {
        m_answer = id;
        m_waiting = true;
    }
}

std::optional<std::string> Page::answer() { return std::exchange(m_answer, std::nullopt); }

void Page::touched()
{
    m_last = Clock::now();
    if (!m_now.firm)
        m_now.end.reset();
}

// True if the screen was dark. A finger that woke it is still to be lifted, which must not press anything.
bool Page::woken()
{
    m_last = Clock::now();
    m_wakes = m_resting;
    return std::exchange(m_resting, false);
}

void Page::press(Key key)
{
    if (key == Key::None || woken() || m_waiting)
        return;
    if (key == Key::Power) {
        m_resting = m_now.rest > 0;
        return;
    }
    touched();
    if (key >= Key::Digit0 && key <= Key::Digit9) {
        if (m_now.pin)
            choose("key " + std::to_string(int(key) - int(Key::Digit0)));
    } else if (key == Key::Delete) {
        if (m_now.pin)
            choose("key delete");
    } else if (key == Key::Back) {
        if (m_languages) {
            m_languages = false;
            prepare();
        } else if (std::any_of(m_now.items.begin(), m_now.items.end(), [](const Item &i) { return i.id == "cancel"; }))
            choose("cancel");
    } else if (key == Key::Ok) {
        if (m_focus < m_items.size())
            choose(std::string(m_items[m_focus].id));
    } else {
        move(key);
    }
}

void Page::move(Key way)
{
    if (m_focus >= m_items.size())
        return;
    // The nearest one that way, and rather straight ahead than to the side.
    const auto middle = [](const Rect &r) { return std::pair(r.x + r.w / 2, r.y + r.h / 2); };
    const auto [x, y] = middle(m_items[m_focus].where);
    int best = std::numeric_limits<int>::max();
    size_t next = m_focus;
    for (size_t i = 0; i < m_items.size(); ++i) {
        const auto [ix, iy] = middle(m_items[i].where);
        int ahead, aside;
        switch (way) {
        case Key::Up: ahead = y - iy, aside = std::abs(ix - x); break;
        case Key::Down: ahead = iy - y, aside = std::abs(ix - x); break;
        case Key::Left: ahead = x - ix, aside = std::abs(iy - y) * 3; break;
        default: ahead = ix - x, aside = std::abs(iy - y) * 3; break;
        }
        if (i != m_focus && ahead > 0 && (way == Key::Up || way == Key::Down || aside < ahead) && ahead * 2 + aside < best) {
            best = ahead * 2 + aside;
            next = i;
        }
    }
    m_focus = next;
}

void Page::hover(int x, int y)
{
    if (deaf() || woken())
        return;
    for (size_t i = 0; i < m_items.size(); ++i)
        if (m_items[i].where.holds(x, y))
            m_focus = i;
}

void Page::touch(int x, int y)
{
    if (deaf() || std::exchange(m_wakes, false) || woken() || m_waiting)
        return;
    touched();
    for (size_t i = 0; i < m_items.size(); ++i)
        if (m_items[i].where.holds(x, y)) {
            m_focus = i;
            choose(std::string(m_items[i].id));
            return;
        }
}

void Page::drag(int up)
{
    if (deaf() || m_wakes || woken())
        return;
    touched();
    m_scroll = std::clamp(m_scroll + up, 0, m_most);
}

std::optional<Clock::duration> Page::until(Clock::time_point now) const
{
    if (m_resting || (m_waiting && !m_now.busy))
        return {};
    if (m_now.busy && m_now.progress < 0)
        return 400ms;
    if (m_now.counts())
        return std::max<Clock::duration>((*m_now.end - now) % 1s + 1ms, 1ms);
    if (m_now.rest)
        return std::max<Clock::duration>(m_last + std::chrono::seconds(m_now.rest) - now, 1ms);
    return {};
}

void Page::pass(Clock::time_point now)
{
    if (m_now.rest && !m_waiting && now - m_last >= std::chrono::seconds(m_now.rest))
        m_resting = true;
    if (!m_waiting && m_now.counts() && now >= *m_now.end) {
        m_now.end.reset();
        choose(std::string(m_now.later));
    }
}

void Page::place(int w, double u, Rect list)
{
    const int gap = int(8 * u);
    int y = list.y;
    size_t from = 0;
    if (m_now.pin && !m_languages) {
        const int side = (list.w - 2 * gap) / 3, high = std::min(int(84 * u), side);
        for (; from < 12; ++from)
            m_items[from].where = {list.x + int(from % 3) * (side + gap), y + int(from / 3) * (high + gap), side, high};
        y += 4 * (high + gap) + gap;
    }
    int total = 0;
    for (size_t i = from; i < m_items.size(); ++i) {
        const int high = int((m_items[i].small ? 60 : 96) * u);
        m_items[i].where = {list.x, y + total, list.w, high};
        total += high + gap;
    }
    m_most = std::max(0, y + total - gap - (list.y + list.h));
    if (m_focus < m_items.size()) {
        const Rect &on = m_items[m_focus].where;
        m_scroll = std::clamp(m_scroll, std::max(0, on.y + on.h - list.y - list.h), std::max(0, on.y - list.y));
    }
    m_scroll = std::clamp(m_scroll, 0, m_most);
    for (Item &item : m_items) {
        item.where.y -= m_scroll;
        if (m_words.rightToLeft() && !item.id.starts_with("key "))
            item.where.x = w - item.where.x - item.where.w;
        // The digits keep their order, as on every telephone.
        else if (m_words.rightToLeft())
            item.where.x += w - 2 * list.x - list.w;
    }
}

void Page::paint(Picture &on, Clock::time_point now, bool main)
{
    if (m_resting) {
        on.fill(0);
        return;
    }
    const bool tall = on.h > on.w, mirror = m_words.rightToLeft();
    const double u = tall ? on.w / 620. : std::min(on.h / 1080., on.w / 1500.);
    const auto s = [&](double size) { return std::max(1, int(std::lround(size * u))); };
    on.fill(ground);

    // On a wide screen what is said is beside what can be chosen, on a phone above it. TVs may cut
    // off the edge, and a phone has round corners and a camera there.
    const int edge = tall ? s(32) : s(96), top = tall ? s(88) : s(84);
    const int left = tall ? on.w - 2 * edge : int((on.w - 2 * edge) * .42);
    const auto line = [&](const std::string &text, int &y, int size, bool bold, uint32_t colour, int width) {
        for (const auto &one : m_fonts.wrap(text, size, bold, width)) {
            y += int(size * 1.1);
            m_fonts.draw(on, one, mirror ? on.w - edge - m_fonts.width(one, size, bold) : edge, y, size, bold, colour);
            y += int(size * .32);
        }
    };
    int y = top;
    line(m_words.say(m_languages ? "Language" : m_now.title), y, s(tall ? 38 : 54), true, white, left);
    y += s(18);
    if (!m_languages) {
        for (const auto &text : m_now.text) {
            line(m_words.say(text), y, s(tall ? 22 : 28), false, dim, left);
            y += s(14);
        }
        if (m_now.counts()) {
            const auto rest = std::chrono::ceil<std::chrono::seconds>(*m_now.end - now).count();
            char time[32];
            snprintf(time, sizeof time, "%d:%02d", int(std::max<long long>(rest, 0) / 60), int(std::max<long long>(rest, 0) % 60));
            line(m_words.say(m_now.laterText + "\t" + time), y, s(tall ? 22 : 28), true, accent, left);
            y += s(14);
        }
        if (m_now.pin && m_now.shown) {
            // A long one from a sheet of paper, in the groups that it is written in there.
            std::string groups = "\u200e"; // Or Arabic would put the last group first.
            for (size_t i = 0; i < m_pin.size(); ++i)
                groups += (i && i % 5 == 0 ? " " : "") + m_pin.substr(i, 1);
            const int before = y;
            line(groups, y, s(tall ? 30 : 34), true, accent, left);
            y = std::max(y, before + s(tall ? 130 : 150)); // What is below must not move while someone types.
        } else if (m_now.pin) {
            // Only how many: somebody may be looking.
            const int dot = s(20);
            for (size_t i = 0; i < std::max<size_t>(m_pin.size(), 4) && i < 16; ++i) {
                const int x = edge + int(i) * dot * 2;
                on.box({mirror ? on.w - x - dot : x, y + s(12), dot, dot}, dot / 2, i < m_pin.size() ? accent : surface);
            }
            y += s(50);
        }
        if (m_now.busy) {
            const Rect bar{edge, y + s(14), left, s(12)};
            Rect full = bar;
            if (m_now.progress >= 0) {
                full.w = bar.w * m_now.progress / 100;
            } else {
                // It moves, so that nobody takes it for stuck.
                const auto step = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() / 400 % 8;
                full.w = bar.w / 8;
                full.x += int(step) * bar.w / 8;
            }
            if (mirror) {
                full.x = on.w - full.x - full.w;
                on.box({on.w - bar.x - bar.w, bar.y, bar.w, bar.h}, bar.h / 2, surface);
            } else {
                on.box(bar, bar.h / 2, surface);
            }
            on.box(full, full.h / 2, accent);
            y += s(40);
        }
    }

    Rect list = tall ? Rect{edge, y + s(16), on.w - 2 * edge, on.h - y - s(16) - s(48)}
                     : Rect{on.w - edge - int((on.w - 2 * edge) * .52), top, int((on.w - 2 * edge) * .52), on.h - 2 * top};
    if (!m_languages && !m_now.log.empty()) {
        // What programs wrote is English, and is there to be photographed or read out to a helper.
        const int size = s(tall ? 15 : 19), high = int(size * 1.4);
        const int room = list.h - int((m_items.size() + 1) * s(68));
        const int most = std::max(1, (room - s(32)) / high);
        std::vector<std::string> lines;
        for (const auto &text : m_now.log)
            for (const auto &one : m_fonts.wrap(text, size, false, list.w - s(48)))
                lines.push_back(one);
        if (int(lines.size()) > most)
            lines.erase(lines.begin(), lines.end() - most);
        const Rect sheet{mirror ? on.w - list.x - list.w : list.x, list.y, list.w, int(lines.size()) * high + s(32)};
        on.box(sheet, s(18), surface);
        for (size_t i = 0; i < lines.size(); ++i)
            m_fonts.draw(on, lines[i], sheet.x + s(24), sheet.y + s(16) + int(i + 1) * high - high / 4, size, false, dim);
        list.y += sheet.h + s(16);
        list.h -= sheet.h + s(16);
    }

    // The other screens show the same, but touch and the arrows go by the first one.
    std::vector<Item> kept;
    if (!main)
        kept = m_items;
    place(on.w, u, list);
    for (size_t i = 0; i < m_items.size(); ++i) {
        const Item &item = m_items[i];
        const Rect &r = item.where;
        if (r.y + r.h <= 0 || r.y >= on.h)
            continue;
        const bool focus = i == m_focus && !m_waiting;
        on.box(r, s(18), focus ? accent : surface);
        const int size = s(tall ? 25 : 29), small = s(tall ? 18 : 21), pad = s(28);
        const uint32_t strong = focus ? onLight : white, weak = focus ? onLight : dim;
        const std::string label = m_fonts.cut(item.label, size, true, r.w - (item.id.starts_with("key ") ? s(8) : 2 * pad));
        const auto x = [&](const std::string &text, int size, bool bold) {
            const int width = m_fonts.width(text, size, bold);
            if (item.id.starts_with("key "))
                return r.x + (r.w - width) / 2;
            return mirror ? r.x + r.w - pad - width : r.x + pad;
        };
        if (item.detail.empty()) {
            m_fonts.draw(on, label, x(label, size, true), r.y + r.h / 2 + size * 9 / 25, size, true, strong);
        } else {
            const std::string detail = m_fonts.cut(item.detail, small, false, r.w - 2 * pad);
            m_fonts.draw(on, label, x(label, size, true), r.y + r.h / 2 - s(5), size, true, strong);
            m_fonts.draw(on, detail, x(detail, small, false), r.y + r.h / 2 + s(27), small, false, weak);
        }
    }
    if (!main)
        m_items = std::move(kept);
}
