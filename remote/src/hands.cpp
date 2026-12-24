#include "hands.h"
#include "qwayland-fake-input.h"
#include <QStringList>
#include <QWaylandClientExtension>
#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon.h>

using namespace Qt::StringLiterals;

class Hands::Kwin : public QWaylandClientExtensionTemplate<Hands::Kwin>, public QtWayland::org_kde_kwin_fake_input
{
public:
    // Version 6 is the first that can type any letter, whatever the keyboard's layout.
    Kwin()
        : QWaylandClientExtensionTemplate(6)
    {
        connect(this, &QWaylandClientExtension::activeChanged, this, [this] { introduce(); });
        initialize();
        introduce();
    }
    ~Kwin() override
    {
        if (isActive())
            destroy();
    }
    bool ready() { return isActive() && QtWayland::org_kde_kwin_fake_input::version() >= 6; }

private:
    void introduce()
    {
        if (isActive())
            authenticate(u"Crumpet Remote"_s, u"A phone that was paired on this screen steers it"_s);
    }
};

Hands::Hands(QObject *parent)
    : QObject(parent)
    , m_kwin(std::make_unique<Kwin>())
{
}

Hands::~Hands() = default;

bool Hands::able() const
{
    return m_kwin->ready();
}

void Hands::key(int code, bool down)
{
    if (able())
        m_kwin->keyboard_key(code, down);
}

void Hands::tap(int code)
{
    key(code, true);
    key(code, false);
}

void Hands::type(const QString &text)
{
    if (!able())
        return;
    for (const char32_t letter : text.toUcs4()) {
        if (letter == U'\n') {
            tap(KEY_ENTER);
            continue;
        }
        const xkb_keysym_t sign = letter < 0x20 || letter == 0x7f ? XKB_KEY_NoSymbol : xkb_utf32_to_keysym(letter);
        if (sign == XKB_KEY_NoSymbol)
            continue;
        m_kwin->keyboard_keysym(sign, 1);
        m_kwin->keyboard_keysym(sign, 0);
    }
}

void Hands::erase(int letters)
{
    for (int i = 0; i < letters; ++i)
        tap(KEY_BACKSPACE);
}

void Hands::move(QPointF by)
{
    if (able())
        m_kwin->pointer_motion(wl_fixed_from_double(by.x()), wl_fixed_from_double(by.y()));
}

void Hands::button(int code, bool down)
{
    if (able())
        m_kwin->button(code, down);
}

void Hands::scroll(QPointF by)
{
    if (!able())
        return;
    if (by.y())
        m_kwin->axis(0, wl_fixed_from_double(by.y()));
    if (by.x())
        m_kwin->axis(1, wl_fixed_from_double(by.x()));
}
