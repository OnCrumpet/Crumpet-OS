// crumpet-repair-screen [--picture WIDTH HEIGHT FILE.ppm] [--share FOLDER [--fonts FOLDER]]
//
// Shows the pages that the script "repair" writes to standard input, and writes what the person
// chose to standard output. README.md says how. It ends with 3 if there is no screen to show
// anything on. With --picture it needs no screen, and paints the last page into a file.
#include "cec.h"
#include "display.h"
#include "input.h"
#include "page.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>

using namespace std::chrono_literals;

// For the tests, which also say what someone does: "press down", "touch 100 200", "drag 50", "later".
static int picture(Page &page, int w, int h, const char *file)
{
    static const std::map<std::string, Key> keys{{"up", Key::Up}, {"down", Key::Down}, {"left", Key::Left}, {"right", Key::Right},
        {"ok", Key::Ok}, {"back", Key::Back}, {"delete", Key::Delete}, {"power", Key::Power}};
    Picture paper(w, h);
    for (std::string line; std::getline(std::cin, line);) {
        const std::string what = line.substr(0, line.find(' '));
        if (what == "press") {
            const std::string key = line.substr(6);
            page.press(keys.contains(key) ? keys.at(key) : Key(int(Key::Digit0) + std::atoi(key.c_str())));
        } else if (what == "touch") {
            int x = 0, y = 0;
            sscanf(line.c_str(), "touch %d %d", &x, &y);
            page.hover(x, y); // As a finger comes down, and is lifted.
            page.touch(x, y);
        } else if (what == "drag") {
            page.drag(std::atoi(line.c_str() + 4));
        } else if (what == "later") {
            page.pass(Clock::now() + 24h);
        } else if (!page.hear(line)) {
            continue;
        }
        if (const auto said = page.answer())
            std::cout << *said << std::endl;
        page.paint(paper, Clock::now(), true); // Where things are is only known then.
    }
    FILE *out = fopen(file, "wb");
    if (!out)
        return 1;
    fprintf(out, "P6\n%d %d\n255\n", w, h);
    for (const uint32_t dot : paper.dots)
        for (const int shift : {16, 8, 0})
            fputc(int(dot >> shift & 255), out);
    return fclose(out) ? 1 : 0;
}

int main(int count, char **given)
{
    std::string share = SHARE, fonts;
    int width = 0, height = 0;
    const char *file = nullptr;
    for (int i = 1; i < count; ++i) {
        const std::string option = given[i];
        if (option == "--share" && i + 1 < count) {
            share = given[++i];
        } else if (option == "--fonts" && i + 1 < count) {
            fonts = given[++i];
        } else if (option == "--picture" && i + 3 < count) {
            width = std::atoi(given[i + 1]), height = std::atoi(given[i + 2]);
            file = given[i + 3];
            i += 3;
        } else {
            std::cerr << "This is started by /usr/lib/crumpet-os/repair.\n";
            return 2;
        }
    }
    Fonts letters(fonts.empty() ? share + "/fonts" : fonts);
    if (!letters.usable()) {
        std::cerr << "The fonts are missing.\n";
        return 1;
    }
    Words words(share + "/words");
    Page page(words, letters);
    if (file)
        return picture(page, width, height, file);

    Display display;
    Input input;
    Cec tv;
    fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL) | O_NONBLOCK);
    const auto began = Clock::now();
    auto looked = began - 1h;
    bool dark = false, ever = false, changed = false, complete = false;
    std::string heard;
    for (;;) {
        // Screens and TVs are plugged in and turned on late.
        const auto every = display.count() ? 3s : 1s;
        if (Clock::now() - looked >= every) {
            looked = Clock::now();
            changed |= display.look();
            tv.look();
            ever |= display.count() > 0;
            if (!ever && Clock::now() - began > 30s) {
                std::cerr << "There is no screen.\n";
                return 3;
            }
        }
        page.pass(Clock::now());
        if (const auto said = page.answer()) {
            std::cout << *said << std::endl;
            changed = true;
        }
        if (page.resting() != dark) {
            dark = !dark;
            // What was on the page must not flash up when the light comes back.
            changed = true;
            if (!dark)
                display.rest(false);
        }
        if (changed && complete) {
            for (size_t i = display.count(); i-- > 0;) {
                const auto [w, h] = display.size(i);
                Picture paper(w, h);
                page.paint(paper, Clock::now(), i == 0);
                if (int x, y; i == 0 && !dark && input.pointer(x, y))
                    for (const auto &[size, colour] : {std::pair(h / 60, 0x0e1014u), std::pair(h / 80, 0xf3f4f8u)})
                        paper.box({x - size / 2, y - size / 2, size, size}, size / 2, colour);
                display.show(i, paper);
            }
            if (dark)
                display.rest(true);
            changed = false;
        }
        std::vector<pollfd> wait{{STDIN_FILENO, POLLIN, 0}};
        input.add(wait);
        tv.add(wait);
        auto rest = std::chrono::ceil<std::chrono::milliseconds>(looked + every - Clock::now());
        bool ticks = false;
        if (const auto until = page.until(Clock::now()); until && *until < rest) {
            rest = std::chrono::ceil<std::chrono::milliseconds>(*until);
            ticks = true;
        }
        const int ready = poll(wait.data(), wait.size(), int(std::max<long long>(rest.count(), 0)));
        changed |= ready == 0 && ticks;
        if (wait[0].revents) {
            char some[4096];
            const ssize_t got = read(STDIN_FILENO, some, sizeof some);
            if (got == 0)
                return 0; // The script is done.
            heard.append(some, size_t(std::max<ssize_t>(got, 0)));
            for (size_t end; (end = heard.find('\n')) != std::string::npos; heard.erase(0, end + 1))
                if (page.hear(heard.substr(0, end)))
                    changed = complete = true;
        }
        const auto [w, h] = display.count() ? display.size(0) : std::pair(1920, 1080);
        changed |= input.read(page, w, h);
        tv.read();
    }
}
