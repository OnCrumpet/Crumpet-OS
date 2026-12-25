// What is shown, for whom, and what comes after it. The ways in (dlna.h, fcast.h) hand over here
// what they were asked for, and nothing goes past the question at the TV.
#pragma once
#include "guests.h"
#include "player.h"

class Kids;

class Stage : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    /// It was let in, and cannot be seen yet.
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    /// Whose it is, while something is shown.
    Q_PROPERTY(QString whose READ whose NOTIFY changed)
    /// Why the last one could not be shown, or empty.
    Q_PROPERTY(QString trouble MEMBER m_trouble NOTIFY changed)
public:
    Stage(Guests *guests, Player *player, Kids *kids, QObject *parent = nullptr);

    /// `then` hears nothing if it will be shown, or else why not. 
    void show(const Guest &guest, const QList<Item> &items, int at, const Guests::Answer &then);
    /// Ends it as the one who sent it wants. The next picture may follow at once.
    void finish();
    /// Goes to another of the list. After it ended, that is asked for like something new.
    bool jump(int to);
    int at() const { return m_at; }
    const QList<Item> &items() const { return m_items; }
    Guests *guests() const { return m_guests; }
    Player *player() const { return m_player; }

    bool busy() const { return m_player->state() != Player::Idle; }
    bool loading() const { return m_player->state() == Player::Loading; }
    /// Nothing for one that sent no name: what stands in for it only fits at the beginning of a sentence.
    QString whose() const { return busy() && m_whose.name != tr("A phone or computer") ? m_whose.name : QString(); }
    /// The addresses of this device, from which nothing is fetched.
    void setOwn(const QList<QHostAddress> &own) { m_own = own; }
    /// Ends it at once.
    Q_INVOKABLE void end();
    Q_INVOKABLE void readTrouble();
Q_SIGNALS:
    void changed();
    /// Another one is shown now, or none any more.
    void turned();
    /// Something that was let in could not be shown.
    void failed(const QString &why);

private:
    void put(int at);
    bool go(int to);
    Guests *m_guests;
    Player *m_player;
    Guest m_whose;
    QList<Item> m_items;
    QList<QHostAddress> m_own;
    QTimer m_turns;
    QString m_trouble;
    int m_at = 0;
};
