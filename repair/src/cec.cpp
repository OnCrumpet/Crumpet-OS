#include "cec.h"
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <initializer_list>
#include <linux/cec.h>
#include <sys/ioctl.h>
#include <unistd.h>

Cec::~Cec()
{
    for (const auto &[path, one] : m_sockets)
        close(one.file);
}

static uint8_t self(int file)
{
    cec_log_addrs mine{};
    return ioctl(file, CEC_ADAP_G_LOG_ADDRS, &mine) || !mine.num_log_addrs ? uint8_t(CEC_LOG_ADDR_INVALID) : mine.log_addr[0];
}

static void say(int file, uint8_t to, std::initializer_list<uint8_t> what)
{
    const uint8_t from = self(file);
    if (from > 14)
        return;
    cec_msg message{};
    message.msg[0] = uint8_t(from << 4 | to);
    message.len = 1;
    for (const uint8_t one : what)
        message.msg[message.len++] = one;
    ioctl(file, CEC_TRANSMIT, &message);
}

static void showThis(int file)
{
    uint16_t place;
    if (!ioctl(file, CEC_ADAP_G_PHYS_ADDR, &place) && place != CEC_PHYS_ADDR_INVALID)
        say(file, CEC_LOG_ADDR_BROADCAST, {CEC_MSG_ACTIVE_SOURCE, uint8_t(place >> 8), uint8_t(place)});
}

void Cec::introduce(Socket &one)
{
    uint16_t place = CEC_PHYS_ADDR_INVALID;
    if (one.ready || ioctl(one.file, CEC_ADAP_G_PHYS_ADDR, &place) || place == CEC_PHYS_ADDR_INVALID)
        return; // No TV on this socket yet.
    if (self(one.file) > 14) {
        cec_log_addrs mine{};
        ioctl(one.file, CEC_ADAP_S_LOG_ADDRS, &mine); // Whatever was left there.
        mine.cec_version = CEC_OP_CEC_VERSION_1_4;
        mine.num_log_addrs = 1;
        mine.vendor_id = CEC_VENDOR_ID_NONE;
        mine.flags = CEC_LOG_ADDRS_FL_ALLOW_RC_PASSTHRU;
        strcpy(mine.osd_name, "Crumpet OS");
        mine.primary_device_type[0] = CEC_OP_PRIM_DEVTYPE_PLAYBACK;
        mine.log_addr_type[0] = CEC_LOG_ADDR_TYPE_PLAYBACK;
        mine.all_device_types[0] = CEC_OP_ALL_DEVTYPE_PLAYBACK;
        if (ioctl(one.file, CEC_ADAP_S_LOG_ADDRS, &mine))
            return;
        if (self(one.file) > 14)
            return; // Still asking around. The next look goes on.
    }
    one.ready = true;
    say(one.file, CEC_LOG_ADDR_TV, {CEC_MSG_IMAGE_VIEW_ON});
    showThis(one.file);
}

void Cec::look()
{
    std::error_code none;
    for (const auto &file : std::filesystem::directory_iterator("/dev", none)) {
        const std::string path = file.path();
        if (!path.starts_with("/dev/cec") || m_sockets.contains(path))
            continue;
        const int opened = open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (opened < 0)
            continue;
        // To answer the TV, and nobody else does while this runs.
        uint32_t mode = CEC_MODE_INITIATOR | CEC_MODE_EXCL_FOLLOWER;
        ioctl(opened, CEC_S_MODE, &mode);
        m_sockets[path] = {opened};
    }
    for (auto &[path, one] : m_sockets)
        introduce(one);
}

void Cec::add(std::vector<pollfd> &wait) const
{
    for (const auto &[path, one] : m_sockets)
        wait.push_back({one.file, POLLIN, 0});
}

void Cec::read()
{
    for (auto it = m_sockets.begin(); it != m_sockets.end();) {
        const int file = it->second.file;
        cec_msg heard{};
        int failed;
        while (!(failed = ioctl(file, CEC_RECEIVE, &heard))) {
            const uint8_t from = heard.msg[0] >> 4;
            const bool toAll = (heard.msg[0] & 15) == CEC_LOG_ADDR_BROADCAST;
            if (heard.len > 1)
                switch (heard.msg[1]) {
                // Many TVs only pass their keys on to what answers these two.
                case CEC_MSG_GIVE_DECK_STATUS: say(file, from, {CEC_MSG_DECK_STATUS, CEC_OP_DECK_INFO_STOP}); break;
                case CEC_MSG_MENU_REQUEST: say(file, from, {CEC_MSG_MENU_STATUS, CEC_OP_MENU_STATE_ACTIVATED}); break;
                case CEC_MSG_GIVE_DEVICE_POWER_STATUS: say(file, from, {CEC_MSG_REPORT_POWER_STATUS, CEC_OP_POWER_STATUS_ON}); break;
                case CEC_MSG_REQUEST_ACTIVE_SOURCE:
                case CEC_MSG_SET_STREAM_PATH: showThis(file); break;
                case CEC_MSG_USER_CONTROL_PRESSED:
                case CEC_MSG_USER_CONTROL_RELEASED: break; // The kernel makes keys of them.
                default:
                    if (!toAll && from != CEC_LOG_ADDR_UNREGISTERED && heard.msg[1] != CEC_MSG_FEATURE_ABORT)
                        say(file, from, {CEC_MSG_FEATURE_ABORT, heard.msg[1], CEC_OP_ABORT_UNRECOGNIZED_OP});
                }
            heard = {};
        }
        if (failed && errno == ENODEV) {
            close(file);
            it = m_sockets.erase(it);
        } else {
            ++it;
        }
    }
}
