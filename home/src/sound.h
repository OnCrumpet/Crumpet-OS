// How loud it is, and where the sound comes out.
#pragma once
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantList>

namespace PulseAudioQt { class Card; class Sink; }

class Sound : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool works READ works NOTIFY changed)
    /// There is a microphone.
    Q_PROPERTY(bool hears READ hears NOTIFY changed)
    Q_PROPERTY(int volume READ volume NOTIFY changed)
    Q_PROPERTY(bool muted READ muted NOTIFY changed)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY changed)
public:
    explicit Sound(QObject *parent = nullptr);
    bool works() const;
    bool hears() const;
    int volume() const;
    bool muted() const;
    QVariantList outputs() const;
    Q_INVOKABLE void step(int by);
    /// How loud, 0 to 100: for a slider under a finger, so nothing says that it changed.
    Q_INVOKABLE void set(int percent);
    Q_INVOKABLE void mute();
    /// One of `outputs`, by its id. Some have to be switched on in their sound card first.
    Q_INVOKABLE void use(const QString &output);
    /// Whatever plays stops where it is, in every app that lets others do that.
    Q_INVOKABLE void pauseAll();
Q_SIGNALS:
    void changed();
    /// The person changed it, so it should be shown.
    void turned();
    /// The sound comes out where the person asked for it. The name is the sound server's.
    void moved(const QString &output);

private:
    /// A way out of a sound card, which may be switched off because the card uses another one.
    struct Way {
        PulseAudioQt::Card *card;
        int profile;
        QString way, id;
    };
    QList<Way> ways() const;
    QList<Way> otherWays() const;
    void arrived();
    void follow();
    void lookAgain();
    void want(int percent);
    int said() const;
    QPointer<PulseAudioQt::Sink> m_sink;
    // What was asked for last, until the sound server had time to do it. It answers later than
    // somebody presses twice, and the second press has to go on from the first.
    int m_wanted = -1, m_waits = 0;
    QTimer m_settles, m_again;
    int m_patience = 35000;
    // Where the person wants it, until it is there: an output, or a way out of a card.
    QString m_asked, m_askedCard;
    QTimer m_forgets;
};
