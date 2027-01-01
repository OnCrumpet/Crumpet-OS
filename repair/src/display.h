#pragma once
#include "paint.h"
#include <memory>
#include <vector>

// Every screen that is connected, without a desktop: straight through the kernel (DRM). In the start
// file's small system that is the picture the firmware set up, later the graphics card's own driver.
class Display {
public:
    Display();
    ~Display();
    // Looks for screens. True if there are others than before.
    bool look();
    size_t count() const { return m_screens.size(); }
    std::pair<int, int> size(size_t screen) const;
    // Without light, as nobody is there.
    void rest(bool dark);
    void show(size_t screen, const Picture &picture);

private:
    struct Card;
    struct Screen;
    std::vector<std::unique_ptr<Card>> m_cards;
    std::vector<std::unique_ptr<Screen>> m_screens;
};
