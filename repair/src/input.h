#pragma once
#include "page.h"
#include <map>
#include <memory>
#include <poll.h>
#include <string>
#include <vector>

// Everything that can be pressed: keyboards, remotes, game controllers, touch screens and mice.
// Read from the kernel, as no desktop is running that would do it.
class Input {
public:
    Input();
    ~Input();
    void add(std::vector<pollfd> &wait) const;
    // Reads what is there and hands it to the page. True if anything happened.
    bool read(Page &page, int width, int height);
    bool pointer(int &x, int &y) const; // of a mouse, once it was moved

private:
    struct Device;
    void look();
    int m_news = -1; // of /dev/input
    std::map<std::string, std::unique_ptr<Device>> m_devices;
    double m_x = -1, m_y = -1;
};
