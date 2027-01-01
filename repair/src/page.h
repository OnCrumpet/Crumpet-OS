#pragma once
#include "paint.h"
#include "words.h"
#include <chrono>
#include <optional>
#include <string>
#include <vector>

enum class Key { None, Up, Down, Left, Right, Ok, Back, Delete, Power, Digit0, Digit9 = Digit0 + 9 };
using Clock = std::chrono::steady_clock;

// One page: what is said on it, what can be chosen, and which of it has the focus. It knows
// neither the screen nor the remote.
class Page {
public:
    Page(Words &words, Fonts &fonts) : m_words(words), m_fonts(fonts) { speak(words.language()); }

    // A line of what the script "repair" sends (see README.md). True when a page is complete.
    bool hear(const std::string &line);
    // What the person did. What they chose, for the script, is in answer().
    void press(Key key);
    void touch(int x, int y);           // in the picture that was painted last with "main"
    void drag(int up);
    void hover(int x, int y);
    std::optional<std::string> answer(); // once
    // How long until something changes by itself.
    std::optional<Clock::duration> until(Clock::time_point now) const;
    void pass(Clock::time_point now);
    void paint(Picture &on, Clock::time_point now, bool main);
    // Nobody is there, so the screen is dark ("rest" in README.md). What wakes it does nothing else.
    bool resting() const { return m_resting; }

private:
    struct Item {
        std::string id, label, detail;
        Rect where;
        bool small = false;
    };
    struct Said {
        std::string title;
        std::vector<std::string> text, log;
        std::vector<Item> items;
        std::string selected;
        bool pin = false, shown = false, busy = false, firm = false;
        int progress = -1;
        int rest = 0; // seconds
        bool button = false; // only a button ends that, not a cheek during a call
        std::string later, laterText; // what is chosen when the time is up
        std::optional<Clock::time_point> end;
        bool counts() const { return end.has_value(); }
    };
    void speak(const std::string &language);
    void choose(const std::string &id);
    void prepare();  // what can be chosen, from what was said
    void place(int w, double u, Rect list);
    void move(Key way);
    void touched();  // someone is there
    bool woken();
    bool deaf() const { return m_resting && m_now.button; }

    Words &m_words;
    Fonts &m_fonts;
    Said m_next, m_now;
    std::vector<Item> m_items;
    size_t m_focus = 0;
    int m_scroll = 0, m_most = 0;
    bool m_languages = false, m_waiting = true, m_resting = false, m_wakes = false;
    Clock::time_point m_last = Clock::now(); // when someone was there
    std::string m_pin;
    std::optional<std::string> m_answer;
};
