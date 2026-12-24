// Soft music while the home screen is what one sees. When it may play is said in ui/Main.qml. Here
// is how: one file, over and over without a gap, eased in and out.
#pragma once
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <atomic>

struct OggOpusFile;
struct pa_context;
struct pa_stream;
struct pa_threaded_mainloop;

class Music : public QObject
{
    Q_OBJECT
    /// There is a file to play.
    Q_PROPERTY(bool able READ able CONSTANT)
    /// The person wants music at all.
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// 0 to 100, beside the volume of the device. 50 is as loud as it was made to be.
    Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY changed)
    /// This is a moment for it.
    Q_PROPERTY(bool fits MEMBER m_fits WRITE setFits NOTIFY changed)
    /// Some app makes a sound, whether or not it says so over MPRIS. Two sounds at once are noise.
    Q_PROPERTY(bool others MEMBER m_others NOTIFY changed)
    Q_PROPERTY(bool plays READ plays NOTIFY changed)
public:
    /// The first of these files that can be played is.
    explicit Music(const QStringList &files, QObject *parent = nullptr);
    ~Music() override;
    bool able() const { return m_file; }
    bool on() const { return m_settings.value("music", true).toBool(); }
    void setOn(bool on);
    int volume() const { return qBound(0, m_settings.value("music-volume", 50).toInt(), 100); }
    void setVolume(int percent);
    void setFits(bool fits);
    bool plays() const { return m_plays; }
Q_SIGNALS:
    void changed();

private:
    void settle();
    void listen();
    void connectSound();
    void openStream();
    void give(size_t bytes);
    QSettings m_settings;
    OggOpusFile *m_file = nullptr;
    pa_threaded_mainloop *m_loop = nullptr;
    pa_context *m_context = nullptr;
    pa_stream *m_stream = nullptr;
    QTimer m_soon;
    bool m_fits = false, m_others = false, m_plays = false;
    /// What the sound's own thread moves towards, and where it is. Only that thread has m_loud.
    std::atomic<bool> m_wanted = false;
    std::atomic<float> m_level = 1;
    float m_loud = 0, m_near = 1;
};
