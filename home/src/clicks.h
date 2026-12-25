// The small sounds of moving and pressing. They are files in clicks/, which its README describes.
#pragma once
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>

struct pa_context;
struct pa_glib_mainloop;

class Clicks : public QObject
{
    Q_OBJECT
public:
    /// `folder` has the sounds, as Ogg Opus.
    explicit Clicks(const QString &folder, QObject *parent = nullptr);
    ~Clicks() override;
    /// "move", "ok", "back" or "edge" (there is nothing further that way).
    Q_INVOKABLE void play(const QString &name);

private:
    void hand();
    static QByteArray read(const QString &path);
    QHash<QString, QByteArray> m_sounds;
    QHash<QString, QElapsedTimer> m_last;
    int m_moves = 0;
    pa_glib_mainloop *m_loop = nullptr;
    pa_context *m_context = nullptr;
};
