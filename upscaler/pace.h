// When to enlarge, and with which filter. Nothing here draws or asks KWin, so test.cpp can try it.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Tells a video from a menu by how the window changes. Times are in milliseconds.
class Pace
{
public:
    // The window changed. `share` is how much of it did: a spinner or a clock is not a video.
    void changed(int64_t now, double share)
    {
        if (share < 0.3) {
            return;
        }
        if (!m_times.empty() && now - m_times.back() > 500) {
            m_slowSince.reset(); // It was paused. That is no reason to look different when it goes on.
            m_paused = true;
        }
        m_times.push_back(now);
        while (now - m_times.front() > 1000) {
            m_times.pop_front();
        }
        const auto count = m_times.size();
        if (const double took = double(now - m_times.front()); took > 800) {
            if (now - m_fastSince > 5000) {
                m_fastBefore = now - m_fastSince > 10000 ? Slowest : m_fast;
                m_fast = Slowest;
                m_fastSince = now;
            }
            m_fast = std::min(m_fast, took / (count - 1));
        }
        if (count >= 18) { // A film has 24 a second.
            m_playing = true;
        }
        if (count >= 8) {
            m_slowSince.reset();
        } else if (!m_slowSince) {
            m_slowSince = now;
        } else if (now - *m_slowSince > 2000) {
            m_playing = false;
        }
    }
    bool playing() const { return m_playing; }
    int count() const { return int(m_times.size()); }
    // From one picture to the next, at the fastest of the last seconds. A filter that is too slow
    // holds up the video as well, and would look fast enough for the pace it caused itself.
    double gap() const { return std::min(m_fast, m_fastBefore); }
    void forget() { *this = Pace(); }
    // Whether there was a pause since this was last asked. What follows may be another video.
    bool paused() { return std::exchange(m_paused, false); }

private:
    static constexpr double Slowest = 1000. / 23.976; // No film has fewer.
    double m_fast = Slowest, m_fastBefore = Slowest;
    int64_t m_fastSince = 0;
    std::deque<int64_t> m_times;
    std::optional<int64_t> m_slowSince;
    bool m_playing = false, m_paused = false;
};

// Picks the best filter that the graphics chip has time for, from what each was measured to take.
class Choice
{
public:
    // `room`: the chip also draws the browser and the desktop, so a filter gets this much of the time.
    explicit Choice(std::vector<std::string> bestFirst = {}, double room = 0.6) : m_filters(std::move(bestFirst)), m_room(room) {}

    // Empty: none fits, leave the picture as it is.
    std::string pick(double gap) const
    {
        // A chip that never says how long it took could be far too slow, and nobody would know.
        if (m_unanswered > 100) {
            return {};
        }
        for (const auto &filter : m_filters) {
            const auto cost = m_cost.find(filter);
            if (cost == m_cost.end() || cost->second.ms <= gap * m_room) {
                return filter;
            }
        }
        return {};
    }
    // One picture took this long. The first few after a change are not typical.
    void took(const std::string &filter, double ms, int64_t now)
    {
        m_unanswered = 0;
        if (filter != m_measuring) {
            m_measuring = filter;
            m_skip = 2;
            m_times.clear();
        }
        if (m_skip > 0) {
            --m_skip;
            return;
        }
        m_times.push_back(ms);
        // The first answer has to come soon: until then a filter that is too slow makes the video stutter.
        const size_t enough = m_cost.contains(filter) ? 12 : 5;
        if (m_times.size() < enough) {
            return;
        }
        const auto middle = m_times.begin() + enough / 2;
        std::ranges::nth_element(m_times, middle);
        m_cost[filter] = {*middle, now};
        m_times.clear();
    }
    // A picture was drawn, and the chip still owes the times of those before it.
    void unanswered() { ++m_unanswered; }
    // This one cannot be drawn. It may only be short of memory now, so later it is tried again.
    void cannot(const std::string &filter, int64_t now) { m_cost[filter] = {std::numeric_limits<double>::infinity(), now}; }
    // None of them can be drawn, which is not the same as too slow.
    bool broken() const
    {
        return std::ranges::all_of(m_filters, [this](const auto &f) { return m_cost.contains(f) && std::isinf(m_cost.at(f).ms); });
    }
    // Another video may find the chip less busy. Only between videos: trying a filter that is
    // too slow makes the picture stutter. What was measured so far stays: a very slow filter can
    // make a video look like it stopped, again and again.
    void anotherVideo(int64_t now)
    {
        std::erase_if(m_cost, [now](const auto &c) { return now - c.second.at > 10 * 60 * 1000; });
    }
    std::optional<double> cost(const std::string &filter) const
    {
        const auto cost = m_cost.find(filter);
        return cost == m_cost.end() || std::isinf(cost->second.ms) ? std::nullopt : std::optional(cost->second.ms);
    }

private:
    struct Cost {
        double ms;
        int64_t at;
    };
    std::vector<std::string> m_filters;
    double m_room;
    std::map<std::string, Cost> m_cost;
    std::string m_measuring;
    int m_skip = 0, m_unanswered = 0;
    std::vector<double> m_times;
};
