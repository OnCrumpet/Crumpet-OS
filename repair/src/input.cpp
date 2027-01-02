#include "input.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <linux/input.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

struct Input::Device {
    int file = -1;
    input_absinfo x{}, y{};
    bool points = false;   // a finger or a pen, on a place of the screen
    bool gamepad = false;
    bool power = false;    // nothing but the buttons of the device itself
    double atX = 0, atY = 0, downY = 0, lastY = 0;
    bool down = false, began = false, dragged = false;
    int leanX = 0, leanY = 0; // the stick
    ~Device() { close(file); }
};

template<size_t n> static bool has(const unsigned char (&bits)[n], int bit) { return bits[bit / 8] >> (bit % 8) & 1; }

Input::Input()
{
    m_news = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    // It becomes readable a moment after it is there.
    inotify_add_watch(m_news, "/dev/input", IN_CREATE | IN_DELETE | IN_ATTRIB);
    look();
}
Input::~Input() { close(m_news); }

void Input::look()
{
    std::error_code none;
    for (const auto &entry : std::filesystem::directory_iterator("/dev/input", none)) {
        const std::string path = entry.path();
        if (!entry.path().filename().string().starts_with("event") || m_devices.contains(path))
            continue;
        auto one = std::make_unique<Device>();
        one->file = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (one->file < 0)
            continue;
        unsigned char keys[KEY_MAX / 8 + 1] = {}, places[ABS_MAX / 8 + 1] = {}, kind[INPUT_PROP_MAX / 8 + 1] = {}, moves[REL_MAX / 8 + 1] = {};
        ioctl(one->file, EVIOCGBIT(EV_KEY, sizeof keys), keys);
        ioctl(one->file, EVIOCGBIT(EV_ABS, sizeof places), places);
        ioctl(one->file, EVIOCGBIT(EV_REL, sizeof moves), moves);
        ioctl(one->file, EVIOCGPROP(sizeof kind), kind);
        one->gamepad = has(keys, BTN_GAMEPAD);
        // A touchpad also says where the finger is, but on itself. It is left alone.
        one->points = has(places, ABS_X) && !one->gamepad && !has(kind, INPUT_PROP_POINTER) && !has(keys, BTN_TOOL_FINGER)
            && (has(keys, BTN_TOUCH) || has(keys, BTN_LEFT));
        ioctl(one->file, EVIOCGABS(ABS_X), &one->x);
        ioctl(one->file, EVIOCGABS(ABS_Y), &one->y);
        const bool presses = has(keys, KEY_ENTER) || has(keys, KEY_OK) || has(keys, KEY_SELECT) || has(keys, KEY_UP) || has(keys, KEY_KPENTER);
        one->power = has(keys, KEY_POWER) && !presses && !one->gamepad && !one->points;
        if (one->power) {
            // Not for this alone: whatever else listens to them goes on.
            m_devices[path] = std::move(one);
            continue;
        }
        if (!presses && !one->gamepad && !one->points && !(has(moves, REL_X) && has(keys, BTN_LEFT)))
            continue; // A lid.
        // Otherwise a text screen behind this page would get the same keys.
        ioctl(one->file, EVIOCGRAB, 1);
        m_devices[path] = std::move(one);
    }
}

void Input::add(std::vector<pollfd> &wait) const
{
    wait.push_back({m_news, POLLIN, 0});
    for (const auto &[path, device] : m_devices)
        wait.push_back({device->file, POLLIN, 0});
}

static Key keyFor(int code)
{
    switch (code) {
    case KEY_UP: case BTN_DPAD_UP: return Key::Up;
    case KEY_DOWN: case BTN_DPAD_DOWN: case KEY_TAB: return Key::Down;
    case KEY_LEFT: case BTN_DPAD_LEFT: return Key::Left;
    case KEY_RIGHT: case BTN_DPAD_RIGHT: return Key::Right;
    case KEY_ENTER: case KEY_KPENTER: case KEY_OK: case KEY_SELECT: case KEY_SPACE: case BTN_SOUTH: case BTN_START: return Key::Ok;
    case KEY_ESC: case KEY_BACK: case KEY_EXIT: case KEY_CANCEL: case BTN_EAST: return Key::Back;
    case KEY_BACKSPACE: case KEY_DELETE: return Key::Delete;
    case KEY_0: case KEY_KP0: case KEY_NUMERIC_0: return Key::Digit0;
    }
    const auto digit = [](int number) { return Key(int(Key::Digit0) + number); };
    if (code >= KEY_1 && code <= KEY_9)
        return digit(code - KEY_1 + 1);
    if (code >= KEY_NUMERIC_1 && code <= KEY_NUMERIC_9)
        return digit(code - KEY_NUMERIC_0);
    static constexpr int pad[] = {KEY_KP1, KEY_KP2, KEY_KP3, KEY_KP4, KEY_KP5, KEY_KP6, KEY_KP7, KEY_KP8, KEY_KP9};
    if (const auto at = std::find(std::begin(pad), std::end(pad), code); at != std::end(pad))
        return digit(int(at - std::begin(pad)) + 1);
    return Key::None;
}

bool Input::read(Page &page, int width, int height)
{
    char news[4096];
    if (::read(m_news, news, sizeof news) > 0)
        look();
    bool any = false;
    for (auto it = m_devices.begin(); it != m_devices.end();) {
        Device &one = *it->second;
        input_event event;
        ssize_t got;
        while ((got = ::read(one.file, &event, sizeof event)) == sizeof event) {
            any = true;
            if (event.type == EV_KEY) {
                if (event.code == BTN_LEFT || event.code == BTN_TOUCH) {
                    if (one.points) {
                        one.down = event.value;
                        one.began = event.value;
                        if (!event.value && !one.dragged)
                            page.touch(int(one.atX), int(one.atY));
                        one.dragged = false;
                    } else if (event.value && m_x >= 0) {
                        page.touch(int(m_x), int(m_y));
                    }
                    continue;
                }
                const Key key = one.power ? (event.code == KEY_POWER ? Key::Power : Key::None) : keyFor(event.code);
                // Holding an arrow goes on. Holding OK must not answer the next question too.
                if (event.value == 1 || (event.value == 2 && key >= Key::Up && key <= Key::Right))
                    page.press(key);
            } else if (event.type == EV_REL && (event.code == REL_X || event.code == REL_Y)) {
                if (m_x < 0)
                    m_x = width / 2., m_y = height / 2.;
                (event.code == REL_X ? m_x : m_y) += event.value;
                m_x = std::clamp(m_x, 0., width - 1.);
                m_y = std::clamp(m_y, 0., height - 1.);
                page.hover(int(m_x), int(m_y));
            } else if (event.type == EV_REL && event.code == REL_WHEEL) {
                page.press(event.value > 0 ? Key::Up : Key::Down);
            } else if (event.type == EV_ABS && one.points) {
                const auto place = [&](const input_absinfo &range, int size) {
                    return range.maximum > range.minimum ? double(event.value - range.minimum) * size / (range.maximum - range.minimum + 1) : 0;
                };
                if (event.code == ABS_X)
                    one.atX = place(one.x, width);
                else if (event.code == ABS_Y)
                    one.atY = place(one.y, height);
            } else if (event.type == EV_ABS && one.gamepad) {
                const auto lean = [&](const input_absinfo &range, int &was, Key less, Key more) {
                    const double middle = (range.minimum + range.maximum) / 2., reach = std::max(1., (range.maximum - range.minimum) / 2.);
                    const double at = (event.value - middle) / reach;
                    // It has to come most of the way back before it counts again.
                    const int now = std::abs(at) > .6 ? (at < 0 ? -1 : 1) : std::abs(at) < .3 ? 0 : was;
                    if (now != was && now)
                        page.press(now < 0 ? less : more);
                    was = now;
                };
                if (event.code == ABS_X)
                    lean(one.x, one.leanX, Key::Left, Key::Right);
                else if (event.code == ABS_Y)
                    lean(one.y, one.leanY, Key::Up, Key::Down);
                else if (event.code == ABS_HAT0X && event.value)
                    page.press(event.value < 0 ? Key::Left : Key::Right);
                else if (event.code == ABS_HAT0Y && event.value)
                    page.press(event.value < 0 ? Key::Up : Key::Down);
            } else if (event.type == EV_SYN && one.points && one.down) {
                if (one.began) {
                    one.began = false;
                    one.downY = one.lastY = one.atY;
                    page.hover(int(one.atX), int(one.atY));
                } else if (one.dragged || std::abs(one.atY - one.downY) > height * .02) {
                    one.dragged = true;
                    page.drag(int(one.lastY - one.atY));
                    one.lastY = one.atY;
                }
            }
        }
        // Unplugged.
        it = got < 0 && errno != EAGAIN && errno != EINTR ? m_devices.erase(it) : std::next(it);
    }
    return any;
}

bool Input::pointer(int &x, int &y) const
{
    x = int(m_x), y = int(m_y);
    return m_x >= 0;
}
