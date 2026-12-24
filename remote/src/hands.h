// Presses keys, types and moves the pointer in whatever is on the screen, as if a remote, a
// keyboard and a mouse were plugged in. KWin does it, for programs whose entry says that they may.
#pragma once
#include <QObject>
#include <QPointF>
#include <memory>

class Hands : public QObject
{
    Q_OBJECT
public:
    explicit Hands(QObject *parent = nullptr);
    ~Hands() override;
    /// Whether KWin lets us.
    bool able() const;
    void key(int code, bool down);
    void type(const QString &text);
    void erase(int letters);
    void move(QPointF by);
    void button(int code, bool down);
    void scroll(QPointF by);

private:
    class Kwin;
    void tap(int code);
    std::unique_ptr<Kwin> m_kwin;
};
