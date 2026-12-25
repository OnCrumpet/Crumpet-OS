// Soft music while the home screen is what one sees. When it may play is said in ui/Main.qml. Here
// is how: a piece in layers, over and over without a gap. Which layers are heard follows the moment,
// and between two moments something is played (mix.h).
#pragma once
#include "mix.h"
#include <QObject>
#include <QSettings>
#include <QTimer>
#include <atomic>
#include <memory>
#include <vector>

struct OggOpusFile;
struct pa_context;
struct pa_stream;
struct pa_threaded_mainloop;

class Music : public QObject
{
    Q_OBJECT
    /// There is something to play.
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
    /// Where someone is: "home", "settings", "child", "alone", "typing" or "left".
    Q_PROPERTY(QString scene MEMBER m_scene WRITE setScene NOTIFY changed)
    /// How far something is that someone watches being installed, 0 to 100, or -1.
    Q_PROPERTY(int percent MEMBER m_percent WRITE setPercent NOTIFY changed)
public:
    /// The person's own file, which is played as it is, or else the layers in this folder. What is
    /// played between them is in its folder "changes".
    Music(const QString &own, const QString &layers, QObject *parent = nullptr);
    ~Music() override;
    bool able() const { return !m_tracks.empty(); }
    bool on() const { return m_settings.value("music", true).toBool(); }
    void setOn(bool on);
    int volume() const { return qBound(0, m_settings.value("music-volume", 50).toInt(), 100); }
    void setVolume(int percent);
    void setFits(bool fits);
    bool plays() const { return m_plays; }
    void setScene(const QString &scene);
    void setPercent(int percent);
    /// What was watched being installed is over: a chime says how it went, on the beat.
    Q_INVOKABLE void installed(bool well);
Q_SIGNALS:
    void changed();

private:
    /// A file that is being played, and the sample it would give next.
    struct Track {
        std::unique_ptr<OggOpusFile, void (*)(OggOpusFile *)> file;
        qint64 length = 0, place = 0;
    };
    static Track open(const QString &path);
    static bool read(Track &track, qint64 place, float *sound, int frames);
    void settle();
    void moment();
    void listen();
    void connectSound();
    void openStream();
    void give(size_t bytes);
    void mix(float *sound, int frames);
    void once(float *sound, int frames);
    void wall(float *ambience, int frames);
    QSettings m_settings;
    /// The layers in the order of Mix, or one file of the person's own. From when the stream is
    /// there these and the mix are used under the lock of the loop only.
    std::vector<Track> m_tracks;
    /// Files for what is played once. Notes of the harp ring into each other, so its file is open
    /// several times.
    struct Voice {
        Track track;
        int number = 0;
    };
    std::array<std::vector<Voice>, Mix::Sounds> m_voices;
    std::array<std::vector<float>, 3> m_chimes;
    std::unique_ptr<Mix> m_mix;
    const std::vector<float> *m_ringing = nullptr;
    size_t m_rung = 0;
    pa_threaded_mainloop *m_loop = nullptr;
    pa_context *m_context = nullptr;
    pa_stream *m_stream = nullptr;
    QTimer m_soon;
    QString m_scene = QStringLiteral("home");
    int m_percent = -1;
    bool m_fits = false, m_others = false, m_plays = false;
    /// What the sound's own thread moves towards, and where it is. Only that thread has m_loud.
    std::atomic<bool> m_wanted = false;
    std::atomic<float> m_level = 1;
    float m_loud = 0, m_near = 1;
    /// Whether the mix is going, and since when it was not, in seconds. Under the lock of the loop.
    bool m_going = false;
    double m_silent = -1;
    /// What the filter in front of the ambience remembers, for each side.
    std::array<double, 4> m_wall{};
};
