// The small sounds of moving and pressing. They are made here, out of a few notes, so there is no
// recording in Crumpet OS and none that belongs to anyone else.
#pragma once
#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>

struct pa_context;
struct pa_glib_mainloop;

class Clicks : public QObject
{
    Q_OBJECT
public:
    explicit Clicks(QObject *parent = nullptr);
    ~Clicks() override;
    /// "move", "ok", "back" or "edge" (there is nothing further that way).
    Q_INVOKABLE void play(const QString &name);

private:
    void hand();
    static QByteArray make(const QString &name);
    pa_glib_mainloop *m_loop = nullptr;
    pa_context *m_context = nullptr;
};
