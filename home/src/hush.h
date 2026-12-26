// Keeps one app silent, whatever it plays, and lets it be heard again. The sound server remembers for
// ever that an app was silent, also when it ends meanwhile or the TV is unplugged. So what was silenced
// here is written down, and gets its sound back when it plays the next time.
#pragma once
#include "silence.h"
#include "whose.h"
#include <QObject>
#include <QSettings>

namespace PulseAudioQt { class SinkInput; }

class Hush : public QObject
{
    Q_OBJECT
public:
    explicit Hush(QObject *parent = nullptr);
    /// This one is silent from now on, and all others are heard. Nobody: all are.
    void only(const Whose &whose);

private:
    static QVariantMap says(PulseAudioQt::SinkInput *input);
    bool theirs(const QVariantMap &says) const;
    silence::Do about(PulseAudioQt::SinkInput *input) const;
    void look(PulseAudioQt::SinkInput *input);
    void lookAtAll();
    Whose m_whose;
    QSettings m_settings;
};
