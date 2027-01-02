#include "display.h"
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <set>
#include <string>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

struct Display::Card {
    std::string path;
    int file = -1;
    std::set<uint32_t> dark; // screens that could not be used
    ~Card() { close(file); }
};

struct Display::Screen {
    Card *card;
    uint32_t connector, crtc, handle = 0, buffer = 0, pitch = 0;
    uint64_t size = 0;
    drmModeModeInfo mode;
    uint8_t *dots = nullptr;

    bool open()
    {
        uint64_t offset;
        if (drmModeCreateDumbBuffer(card->file, mode.hdisplay, mode.vdisplay, 32, 0, &handle, &pitch, &size))
            return false;
        if (drmModeAddFB(card->file, mode.hdisplay, mode.vdisplay, 24, 32, pitch, handle, &buffer)
            || drmModeMapDumbBuffer(card->file, handle, &offset))
            return false;
        void *at = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, card->file, off_t(offset));
        if (at == MAP_FAILED)
            return false;
        dots = static_cast<uint8_t *>(at);
        memset(dots, 0, size);
        return drmModeSetCrtc(card->file, crtc, buffer, 0, 0, &connector, 1, &mode) == 0;
    }
    ~Screen()
    {
        if (dots)
            munmap(dots, size);
        if (buffer)
            drmModeRmFB(card->file, buffer);
        if (handle)
            drmModeDestroyDumbBuffer(card->file, handle);
    }
};

Display::Display() = default;
Display::~Display()
{
    m_screens.clear();
    m_cards.clear();
}

bool Display::look()
{
    bool news = false;
    std::error_code none;
    // The firmware's picture goes away when the real driver comes.
    std::erase_if(m_cards, [&](const auto &card) {
        struct stat now, had;
        if (!stat(card->path.c_str(), &now) && !fstat(card->file, &had) && now.st_ino == had.st_ino)
            return false; // The new one may have the name of the old one.
        news |= std::erase_if(m_screens, [&](const auto &screen) { return screen->card == card.get(); }) > 0;
        return true;
    });
    for (const auto &file : std::filesystem::directory_iterator("/dev/dri", none)) {
        const std::string path = file.path();
        if (!file.path().filename().string().starts_with("card")
            || std::any_of(m_cards.begin(), m_cards.end(), [&](const auto &card) { return card->path == path; }))
            continue;
        auto card = std::make_unique<Card>();
        card->path = path;
        card->file = open(path.c_str(), O_RDWR | O_CLOEXEC);
        uint64_t able = 0;
        // Whoever had the screen before may still be on the way out: then the next look gets it.
        if (card->file < 0 || drmGetCap(card->file, DRM_CAP_DUMB_BUFFER, &able) || !able || (!drmIsMaster(card->file) && drmSetMaster(card->file)))
            continue;
        m_cards.push_back(std::move(card));
    }
    for (const auto &card : m_cards) {
        drmModeRes *has = drmModeGetResources(card->file);
        if (!has)
            continue;
        for (int i = 0; i < has->count_connectors; ++i) {
            const uint32_t id = has->connectors[i];
            const auto had = std::find_if(m_screens.begin(), m_screens.end(), [&](const auto &s) { return s->card == card.get() && s->connector == id; });
            // Asking the screen itself takes long and can make it flicker, so only while there is none.
            drmModeConnector *plug = m_screens.empty() ? drmModeGetConnector(card->file, id) : drmModeGetConnectorCurrent(card->file, id);
            if (!plug)
                continue;
            const bool there = plug->connection == DRM_MODE_CONNECTED && plug->count_modes > 0;
            if (!there)
                card->dark.erase(id);
            if (!there && had != m_screens.end()) {
                m_screens.erase(had);
                news = true;
            } else if (there && had == m_screens.end() && !card->dark.contains(id)) {
                auto screen = std::make_unique<Screen>();
                screen->card = card.get();
                screen->connector = id;
                screen->mode = plug->modes[0];
                for (int m = 0; m < plug->count_modes; ++m)
                    if (plug->modes[m].type & DRM_MODE_TYPE_PREFERRED) {
                        screen->mode = plug->modes[m];
                        break;
                    }
                // Each screen needs a part of the card that no other one uses.
                bool shown = false;
                for (int e = 0; e < plug->count_encoders && !shown; ++e) {
                    drmModeEncoder *way = drmModeGetEncoder(card->file, plug->encoders[e]);
                    for (int c = 0; way && c < has->count_crtcs && !shown; ++c) {
                        const bool taken = std::any_of(m_screens.begin(), m_screens.end(), [&](const auto &s) { return s->card == card.get() && s->crtc == has->crtcs[c]; });
                        if (!(way->possible_crtcs & (1u << c)) || taken)
                            continue;
                        screen->crtc = has->crtcs[c];
                        shown = screen->dots ? drmModeSetCrtc(card->file, screen->crtc, screen->buffer, 0, 0, &screen->connector, 1, &screen->mode) == 0 : screen->open();
                    }
                    drmModeFreeEncoder(way);
                }
                if (shown) {
                    m_screens.push_back(std::move(screen));
                    news = true;
                } else {
                    card->dark.insert(id);
                }
            }
            drmModeFreeConnector(plug);
        }
        drmModeFreeResources(has);
    }
    return news;
}

std::pair<int, int> Display::size(size_t screen) const { return {m_screens[screen]->mode.hdisplay, m_screens[screen]->mode.vdisplay}; }

void Display::rest(bool dark)
{
    for (const auto &screen : m_screens) {
        drmModeObjectProperties *all = drmModeObjectGetProperties(screen->card->file, screen->connector, DRM_MODE_OBJECT_CONNECTOR);
        for (uint32_t i = 0; all && i < all->count_props; ++i) {
            drmModePropertyRes *one = drmModeGetProperty(screen->card->file, all->props[i]);
            if (one && !strcmp(one->name, "DPMS"))
                drmModeConnectorSetProperty(screen->card->file, screen->connector, one->prop_id, dark ? DRM_MODE_DPMS_OFF : DRM_MODE_DPMS_ON);
            drmModeFreeProperty(one);
        }
        drmModeFreeObjectProperties(all);
    }
}

void Display::show(size_t which, const Picture &picture)
{
    const Screen &screen = *m_screens[which];
    for (int y = 0; y < picture.h; ++y)
        memcpy(screen.dots + size_t(y) * screen.pitch, picture.dots.data() + size_t(y) * picture.w, size_t(picture.w) * 4);
    // Some drivers only look when they are told.
    drmModeDirtyFB(screen.card->file, screen.buffer, nullptr, 0);
}
