// The two things KWin gives to the program it starts as its keyboard: what the focused text field
// says and takes, and a place at the bottom of the screen that apps make room for.
#pragma once
#include <QWaylandClientExtension>
#include <wayland-client.h>
#include "qwayland-input-method-unstable-v1.h"
#include <memory>

class QWindow;

/// One text field having the focus. KWin makes a new one each time.
class TextField : public QObject, public QtWayland::zwp_input_method_context_v1
{
    Q_OBJECT
public:
    explicit TextField(struct ::zwp_input_method_context_v1 *context) : zwp_input_method_context_v1(context) {}
    ~TextField() override { destroy(); }
    void type(const QString &text) { commit_string(m_serial, text); }
    /// Puts this in the place of the last character. Only for an app that says what is
    /// around its cursor.
    void swap(const QString &text);
    /// A key by its X11 name, for what is not text.
    void press(uint key);
Q_SIGNALS:
    void around(const QString &before, const QString &after);
    void wants(uint hint, uint purpose);
    /// All was told that there is to tell. This also comes when the app wants the keyboard again.
    void told();

protected:
    void zwp_input_method_context_v1_surrounding_text(const QString &text, uint32_t cursor, uint32_t anchor) override;
    void zwp_input_method_context_v1_content_type(uint32_t hint, uint32_t purpose) override { Q_EMIT wants(hint, purpose); }
    void zwp_input_method_context_v1_commit_state(uint32_t serial) override { m_serial = serial; Q_EMIT told(); }

private:
    uint32_t m_serial = 0;
};

class InputMethod : public QWaylandClientExtensionTemplate<InputMethod>, public QtWayland::zwp_input_method_v1
{
    Q_OBJECT
public:
    InputMethod() : QWaylandClientExtensionTemplate(1) { initialize(); }
    TextField *field() const { return m_field.get(); }
Q_SIGNALS:
    void fieldChanged();

protected:
    void zwp_input_method_v1_activate(struct ::zwp_input_method_context_v1 *id) override;
    void zwp_input_method_v1_deactivate(struct ::zwp_input_method_context_v1 *context) override;

private:
    std::unique_ptr<TextField> m_field;
};

class Panel : public QWaylandClientExtensionTemplate<Panel>, public QtWayland::zwp_input_panel_v1
{
    Q_OBJECT
public:
    Panel() : QWaylandClientExtensionTemplate(1) { initialize(); }
    /// Before the window is made: Qt then gives it no part of its own to play on the screen.
    void take(QWindow *window);
    bool eventFilter(QObject *window, QEvent *event) override;

private:
    void place(QWindow *window);
    struct ::zwp_input_panel_surface_v1 *m_surface = nullptr;
};
