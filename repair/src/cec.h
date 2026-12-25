#pragma once
#include <map>
#include <poll.h>
#include <string>
#include <vector>

// The TV's own remote, over the HDMI cable. The kernel turns its keys into those of a keyboard, once
// the device has introduced itself to the TV. This only does what makes a TV pass its keys on; the
// home screen's src/cec.cpp does all of it.
class Cec {
public:
    ~Cec();
    void look();
    void add(std::vector<pollfd> &wait) const;
    void read();

private:
    struct Socket {
        int file;
        bool ready = false;
    };
    static void introduce(Socket &one);
    std::map<std::string, Socket> m_sockets;
};
