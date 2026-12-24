#include "panel.h"
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <QScreen>
#include <QWindow>

void TextField::swap(const QString &text)
{
    // Not with the delete key: keys and text go different ways through an app, and in Qt the text
    // overtakes the key.
    delete_surrounding_text(-1, 1);
    type(text);
}

void TextField::press(uint key)
{
    keysym(m_serial, 0, key, WL_KEYBOARD_KEY_STATE_PRESSED, 0);
    keysym(m_serial, 0, key, WL_KEYBOARD_KEY_STATE_RELEASED, 0);
}

void TextField::zwp_input_method_context_v1_surrounding_text(const QString &text, uint32_t cursor, uint32_t anchor)
{
    // Both count bytes. What is selected goes when something is typed.
    const QByteArray bytes = text.toUtf8();
    Q_EMIT around(QString::fromUtf8(bytes.left(qMin(cursor, anchor))), QString::fromUtf8(bytes.mid(qMax(cursor, anchor))));
}

void InputMethod::zwp_input_method_v1_activate(struct ::zwp_input_method_context_v1 *id)
{
    m_field = std::make_unique<TextField>(id);
    Q_EMIT fieldChanged();
}

void InputMethod::zwp_input_method_v1_deactivate(struct ::zwp_input_method_context_v1 *context)
{
    if (!m_field || m_field->object() != context)
        return;
    m_field.reset();
    Q_EMIT fieldChanged();
}

void Panel::take(QWindow *window)
{
    // With both of these Qt leaves the surface to us. It is all that a panel needs from Qt, so no
    // plugin with its private headers.
    qputenv("QT_WAYLAND_USE_BYPASSWINDOWMANAGERHINT", "1");
    window->setFlags(window->flags() | Qt::BypassWindowManagerHint | Qt::FramelessWindowHint);
    window->installEventFilter(this);
}

bool Panel::eventFilter(QObject *window, QEvent *event)
{
    if (event->type() == QEvent::PlatformSurface) {
        if (static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated)
            place(static_cast<QWindow *>(window));
        else if (m_surface)
            zwp_input_panel_surface_v1_destroy(std::exchange(m_surface, nullptr));
    }
    return QObject::eventFilter(window, event);
}

void Panel::place(QWindow *window)
{
    auto *surface = reinterpret_cast<wl_surface *>(window->winId()); // what it is on Wayland
    const auto *screen = window->screen()->nativeInterface<QNativeInterface::QWaylandScreen>();
    if (!isActive() || !surface || !screen)
        return;
    m_surface = get_input_panel_surface(surface);
    zwp_input_panel_surface_v1_set_toplevel(m_surface, screen->output(), ZWP_INPUT_PANEL_SURFACE_V1_POSITION_CENTER_BOTTOM);
}
