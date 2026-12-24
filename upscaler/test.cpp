// SPDX-License-Identifier: GPL-3.0-only
#include "pace.h"
#include <cstdio>

static int failed = 0;
static void check(const char *what, bool ok)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failed += !ok;
}

int main()
{
    int64_t now = 100000;
    const auto play = [&now](Pace &pace, double gap, int times, double share = 0.7) {
        for (double t = 0; t < gap * times; t += gap) {
            pace.changed(now + int64_t(t), share);
        }
        now += int64_t(gap * times);
    };
    {
        Pace p;
        play(p, 1000. / 23.976, 10);
        check("not at once", !p.playing());
        play(p, 1000. / 23.976, 20);
        check("a film is a video", p.playing());
        check("the gap of a film", p.gap() > 41 && p.gap() < 43);
        now += 60000;
        play(p, 1000. / 23.976, 3);
        check("it goes on after a pause", p.playing());
        now += 60000;
        play(p, 300, 1);
        check("one change in a pause is nothing", p.playing());
        play(p, 300, 12);
        check("a menu that changes now and then is not a video", !p.playing());
    }
    {
        Pace p;
        play(p, 16.7, 200, 0.05);
        check("a small thing that moves is not a video", !p.playing());
        play(p, 1000, 20);
        check("a slide show is not a video", !p.playing());
    }
    {
        Choice c({"best", "light", "plain"});
        const auto run = [&](const char *f, double ms, int n) {
            for (int i = 0; i < n; ++i) {
                c.took(f, ms, now);
            }
        };
        check("the best is tried first", c.pick(41.7) == "best");
        run("best", 200, 4);
        run("best", 20, 12);
        check("the slow start does not count", c.pick(41.7) == "best");
        check("60 a second needs a lighter one", c.pick(16.7) == "light");
        run("light", 11, 16);
        check("and then the lightest", c.pick(16.7) == "plain");
        run("plain", 12, 16);
        check("or none", c.pick(16.7).empty());
        check("a film still gets the best", c.pick(41.7) == "best");
        run("best", 30, 16);
        check("it steps down when the chip gets slower", c.pick(41.7) == "light");
        c.anotherVideo(now + 1000);
        check("and does not try again at once", c.pick(41.7) == "light");
        c.anotherVideo(now + 11 * 60 * 1000);
        check("but does later", c.pick(41.7) == "best");
    }
    return failed != 0;
}
