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
        play(p, 16.7, 120);
        check("the gap of 60 a second", p.gap() > 16 && p.gap() < 18);
        play(p, 40, 110); // For most of five seconds, over the end of a stretch that is looked at.
        check("a video that a filter slows down keeps its own pace", p.gap() < 18);
        play(p, 1000. / 23.976, 300);
        check("a film after something faster gets the time of a film", p.gap() > 41);
        play(p, 120, 100);
        check("nothing is slower than a film", p.gap() < 42);
        play(p, 16.7, 400);
        now += 60000;
        play(p, 1000. / 23.976, 40);
        check("what was before a pause does not count", p.gap() > 41);
        check("and there was one", p.paused() && !p.paused());
    }
    {
        Pace p;
        play(p, 50, 40);
        check("a film that loses some pictures is a video", p.playing());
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
        run("best", 200, 2);
        run("best", 20, 2);
        run("best", 200, 1);
        run("best", 20, 2);
        check("the slow start does not count, nor one slow picture", c.pick(41.7) == "best" && c.cost("best") == 20);
        check("60 a second needs a lighter one", c.pick(16.7) == "light");
        run("light", 11, 7);
        check("and then the lightest", c.pick(16.7) == "plain");
        run("plain", 12, 16);
        check("or none", c.pick(16.7).empty());
        check("too slow is not broken", !c.broken());
        check("a film still gets the best", c.pick(41.7) == "best");
        run("best", 30, 9);
        check("a few slow pictures later on change nothing", c.pick(41.7) == "best");
        run("best", 30, 5);
        check("it steps down when the chip gets slower", c.pick(41.7) == "light");
        c.anotherVideo(now + 9 * 60 * 1000);
        check("and does not try again at once", c.pick(41.7) == "light");
        c.anotherVideo(now + 11 * 60 * 1000);
        check("but does later", c.pick(41.7) == "best");
    }
    {
        Choice c({"best", "light"});
        for (int i = 0; i < 4; ++i) { // Two pictures at a time, and then it looks as if the video stopped.
            c.anotherVideo(now);
            c.took("best", 300, now);
            c.took("best", 300, now);
        }
        check("a very slow filter is found out", c.pick(41.7) == "light");
    }
    {
        Choice c({"best", "light"});
        for (const double ms : {30, 30, 10, 30, 30, 30, 10}) {
            c.took("best", ms, now);
        }
        check("nor does one fast picture", c.pick(41.7) == "light");
    }
    {
        Choice c({"best", "light"});
        c.cannot("best", now);
        check("one that cannot be drawn makes room for the next", c.pick(41.7) == "light" && !c.broken() && !c.cost("best"));
        c.anotherVideo(now + 9 * 60 * 1000);
        check("and is not tried again at once", c.pick(41.7) == "light");
        c.cannot("light", now);
        check("without any it is broken", c.pick(41.7).empty() && c.broken());
        c.anotherVideo(now + 11 * 60 * 1000);
        check("until it is tried again", c.pick(41.7) == "best" && !c.broken());
    }
    {
        Choice c({"best"});
        for (int i = 0; i < 10; ++i) {
            c.unanswered();
        }
        check("a chip may take a while to say how long it took", c.pick(41.7) == "best");
        for (int i = 0; i < 200; ++i) {
            c.unanswered();
        }
        check("a chip that never says how long it took is left alone", c.pick(41.7).empty() && !c.broken());
        c.took("best", 5, now);
        check("unless it does so after all", c.pick(41.7) == "best");
    }
    {
        Choice c({"best"}, 10);
        for (int i = 0; i < 10; ++i) {
            c.took("best", 200, now);
        }
        check("it may be given more of the time", c.pick(41.7) == "best");
    }
    return failed != 0;
}
