// A short, soft sound when the device was switched on and its home screen is there. When the moment
// fits is said in ui/Main.qml. It is heard once for each start of the device: not when this program
// starts again, and not after sleep.
#pragma once
#include <QDeadlineTimer>
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <atomic>
#include <chrono>
#include <memory>
#include <vector>

struct pa_context;
struct pa_stream;
struct pa_threaded_mainloop;

/// What is given to the sound server, one stretch after the other. It touches no sound card, so the
/// tests can listen to it.
class Once
{
public:
    static constexpr int rate = 48000; // Opus knows no other.
    /// Silence comes first: a TV that wakes up for a sound swallows the beginning.
    static constexpr int before = rate * 3 / 2, fade = rate / 2;
    /// Two channels, one after the other in each frame.
    explicit Once(std::vector<qint16> sound) : m_sound(std::move(sound)) {}
    int length() const { return before + int(m_sound.size() / 2); }
    /// The next frames. False once there is nothing left to hear, and then they are silence.
    bool give(qint16 *to, int frames);
    /// The moment is over: it fades away from here. From any thread.
    void leave() { m_leaves = true; }
    /// Past the silence, so someone may have heard it.
    bool begun() const { return m_at > before; }
    /// From the start again. Only when nobody asks for more.
    void rewind() { m_at = 0; m_faded = 0; m_leaves = false; }

private:
    std::vector<qint16> m_sound;
    std::atomic<bool> m_leaves = false;
    int m_at = 0, m_faded = 0;
};

class Startup : public QObject
{
    Q_OBJECT
    /// There is something to play.
    Q_PROPERTY(bool able READ able CONSTANT)
    /// The person wants it. A change counts from the next start on.
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY changed)
    /// This is a moment for it.
    Q_PROPERTY(bool fits MEMBER m_fits WRITE setFits NOTIFY changed)
    /// It is heard, or may still come. The music waits for that.
    Q_PROPERTY(bool ringing READ ringing NOTIFY changed)
public:
    /// `boot` is another one each time the device starts. A sound that could not come within
    /// `patience` would only startle.
    Startup(const QString &file, const QByteArray &boot = thisBoot(), std::chrono::milliseconds patience = std::chrono::seconds(10), QObject *parent = nullptr);
    ~Startup() override;
    static QByteArray thisBoot();
    bool able() const { return m_able; }
    bool on() const { return m_settings.value("startup-sound", true).toBool(); }
    void setOn(bool on);
    void setFits(bool fits);
    bool ringing() const { return m_state == Waits || m_state == Plays; }
Q_SIGNALS:
    void changed();

protected:
    /// The way to the loudspeakers. The tests have their own, as they have no sound server.
    virtual void openLoop();
    void ends();
    void over();
    std::unique_ptr<Once> m_once;
    /// How long it may wait, and then how long it may take.
    QTimer m_patience;

private:
    enum State { Waits, Plays, Over };
    void play();
    void leave();
    void openStream();
    void letGo();
    QSettings m_settings;
    QDeadlineTimer m_tooLate;
    State m_state = Over;
    bool m_able = false, m_fits = false;
    int m_try = 0; // Changes only while the sound has no thread.
    pa_threaded_mainloop *m_loop = nullptr;
    pa_context *m_context = nullptr;
    pa_stream *m_stream = nullptr;
    bool m_drains = false; // Only the sound's own thread has it.
};
