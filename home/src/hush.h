// Keeps one app silent, whatever it plays, and lets it be heard again. The sound server remembers for
// ever that an app was silent, also when it ends meanwhile or the TV is unplugged. So what was silenced
// here is written down, and gets its sound back when it plays the next time.
#pragma once
#include "silence.h"
#include "whose.h"
#include <QHash>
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
    static QString keyOf(PulseAudioQt::SinkInput *input);
    bool theirs(PulseAudioQt::SinkInput *input) const;
    silence::Do about(PulseAudioQt::SinkInput *input) const;
    void look(PulseAudioQt::SinkInput *input);
    void lookAtAll();
    Whose m_whose;
    QHash<PulseAudioQt::SinkInput *, QString> m_restored; // with its key
    QSettings m_settings;
};
