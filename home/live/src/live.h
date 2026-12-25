// What the screens show and ask for. Everything about the television itself is in the files beside it.
#pragma once
#include "channels.h"
#include "picture.h"
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Live : public QObject
{
    Q_OBJECT
    /// Those to go through: { id, number, name, radio, favourite }
    Q_PROPERTY(QVariantList channels MEMBER m_shown NOTIFY channelsChanged)
    /// Also those that somebody took away: { id, number, name, favourite, away }
    Q_PROPERTY(QVariantList everyChannel READ everyChannel NOTIFY channelsChanged)
    Q_PROPERTY(int encrypted READ encrypted NOTIFY channelsChanged)
    /// Which of the channels is on, or -1.
    Q_PROPERTY(int at MEMBER m_at NOTIFY atChanged)
    /// Goes up when the guide has something new, and each minute.
    Q_PROPERTY(int news MEMBER m_news NOTIFY newsChanged)
    /// Paused for so long that it let go of the tuner. `pause(false)` shows what is on then.
    Q_PROPERTY(bool resting READ resting NOTIFY pausedChanged)
    /// "", "tuner" (none is plugged in), "busy", "other", "signal", "encrypted" or "unplayable"
    Q_PROPERTY(QString trouble MEMBER m_trouble NOTIFY troubleChanged)
    /// It could not be played, and is tried again and again.
    Q_PROPERTY(bool failing READ failing NOTIFY changed)
    Q_PROPERTY(bool paused MEMBER m_paused NOTIFY pausedChanged)
    /// How many seconds the picture is behind what is sent now. 0 when it is live.
    Q_PROPERTY(int behind MEMBER m_behind NOTIFY behindChanged)
    Q_PROPERTY(bool searching MEMBER m_searching NOTIFY searchChanged)
    /// From 0 to 1.
    Q_PROPERTY(double progress MEMBER m_progress NOTIFY searchChanged)
    Q_PROPERTY(int found READ found NOTIFY searchChanged)
    /// Looked at while there are no channels yet.
    Q_PROPERTY(bool plugged MEMBER m_plugged NOTIFY pluggedChanged)
public:
    explicit Live(QObject *parent = nullptr);
    ~Live() override;
    Q_INVOKABLE void setPicture(Picture *picture);

    Q_INVOKABLE void watch(int at);
    Q_INVOKABLE void watchId(const QString &id);
    /// The channel that was on last, or the first.
    Q_INVOKABLE void begin();
    Q_INVOKABLE void step(int by);
    /// Whether there is one with this number.
    Q_INVOKABLE bool type(const QString &number);
    Q_INVOKABLE void pause(bool is);
    /// Goes back or on by so many seconds, as far as it is kept.
    Q_INVOKABLE void jump(int seconds);
    Q_INVOKABLE void toLive();
    /// Shows and receives nothing until something is asked for.
    Q_INVOKABLE void stop();
    /// Someone went to the home screen, or came back.
    Q_INVOKABLE void leave();
    Q_INVOKABLE void comeBack();

    Q_INVOKABLE void search(bool everywhere);
    Q_INVOKABLE void stopSearch();
    Q_INVOKABLE void setFavourite(const QString &id, bool is);
    Q_INVOKABLE void setAway(const QString &id, bool is);
    /// { start, end, title, about }, in seconds since 1970
    Q_INVOKABLE QVariantList guide(const QString &id, double from, double to) const;
    /// What is on at the moment that is on the screen, and next.
    Q_INVOKABLE QVariantList nowAndNext(const QString &id) const;
    Q_INVOKABLE QString clock(double seconds) const;
    Q_INVOKABLE QString day(double seconds) const;

    QVariantList everyChannel() const;
    int encrypted() const { return m_channels.encrypted(); }
    int found() const { return m_channels.foundSoFar(); }
    bool playing() const { return started() && !m_paused; }
    /// Something of the channel was already seen, or heard.
    bool failing() const { return m_failed > 0; }
    bool started() const { return m_store && m_picture && m_picture->seen(); }
    QString title() const;
    bool resting() const { return m_resting; }
    /// In seconds. Whoever does not come back by then wants to see what is on then. The tests are quicker.
    qint64 patience = 30 * 60;
    Receiver &receiver() { return m_receiver; }
    /// Goes through all known frequencies for the guide, without a screen, and then calls `then`.
    void fetchGuide(const std::function<void()> &then);
Q_SIGNALS:
    void channelsChanged();
    void atChanged();
    void newsChanged();
    void troubleChanged();
    void pausedChanged();
    void behindChanged();
    void searchChanged();
    void pluggedChanged();
    /// The search has ended. GOOD: there are channels.
    void searched(bool good);
    /// It plays, or no longer does, or something else.
    void changed();
private:
    void start();
    void rest();
    void beResting();
    void show(qint64 place);
    void refill();
    void look();
    void say(Receiver::Trouble what);
    void setTrouble(const QString &what);
    bool forgotten() const;
    void forget();
    void setAwake(bool is);
    Channels m_channels;
    Receiver m_receiver;
    QPointer<Picture> m_picture;
    std::shared_ptr<Store> m_store;
    QVariantList m_shown;
    QTimer m_looks, m_minute, m_plug, m_busy, m_retry;
    QString m_trouble;
    int m_at = -1, m_news = 0, m_behind = 0, m_failed = 0;
    double m_progress = 0;
    bool m_plugged = false, m_paused = false, m_searching = false, m_isLive = true, m_left = false, m_wasPaused = false, m_awake = false, m_atsc = false;
    /// m_on: a channel is to be on, though maybe not at this moment. m_hold: nor once the search has ended.
    bool m_resting = false, m_on = false, m_hold = false;
    qint64 m_pausedAt = 0;
    uint m_ticket = 0;
};
