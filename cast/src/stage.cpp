#include "stage.h"
#include "kids.h"

Stage::Stage(Guests *guests, Player *player, Kids *kids, QObject *parent)
    : QObject(parent)
    , m_guests(guests)
    , m_player(player)
{
    m_turns.setSingleShot(true);
    const auto next = [this] {
        if (!go(m_at + 1))
            Q_EMIT turned();
    };
    connect(&m_turns, &QTimer::timeout, this, next);
    connect(player, &Player::finished, this, next);
    connect(player, &Player::changed, this, [this, kids] {
        kids->watch(busy());
        if (m_player->state() == Player::Playing)
            m_guests->keep(m_whose.address);
        // A picture in a list has its time from when it can be seen.
        if (m_player->state() == Player::Playing && !m_items.isEmpty() && m_items[m_at].showFor > 0) {
            if (!m_turns.isActive())
                m_turns.start(int(m_items[m_at].showFor * 1000));
        } else {
            m_turns.stop();
        }
        Q_EMIT changed();
    });
    connect(player, &Player::closed, this, [this] {
        m_items.clear();
        m_at = 0;
        Q_EMIT turned();
    });
    connect(player, &Player::failed, this, [this] {
        // What is on the phone itself has nothing to do with apps for paid films.
        m_trouble = !m_items.isEmpty() && rules::isFromHome(m_items[m_at]) ? tr("This could not be shown. Try sending it once more.")
            : tr("This could not be shown. Many apps with paid films only let their own app or a certified device show them. Open that app or its website on the TV instead.");
        m_items.clear();
        m_at = 0;
        Q_EMIT changed();
        Q_EMIT failed(m_trouble);
        Q_EMIT turned();
    });
    // A child came, or someone took all permissions back.
    connect(guests, &Guests::emptied, this, &Stage::end);
}

void Stage::show(const Guest &guest, const QList<Item> &items, int at, const Guests::Answer &then)
{
    for (const Item &item : items) {
        // The live screen only from the computer that asked: nobody lends their yes to another.
        const bool good = item.url.isEmpty() ? !item.content.isEmpty() && !rules::isScreen(item)
            : rules::mayFetch(item.url, m_own) && (!rules::isScreen(item) || QHostAddress(item.url.host()).isEqual(guest.address, QHostAddress::TolerantConversion));
        if (!good)
            return then(tr("The TV cannot fetch this from there."));
    }
    if (items.isEmpty())
        return then(tr("The TV cannot fetch this from there."));
    m_guests->ask(guest, [this, guest, items, at, then](const QString &why) {
        if (why.isEmpty()) {
            m_whose = guest;
            m_items = items;
            m_trouble.clear();
            put(at);
        }
        then(why);
    });
}

void Stage::put(int at)
{
    m_turns.stop();
    m_at = at;
    m_player->play(m_items[at]);
    Q_EMIT turned();
}

bool Stage::jump(int to)
{
    if (busy())
        return go(to);
    if (to < 0 || to >= m_items.size())
        return false;
    show(m_whose, m_items, to, [](const QString &) {});
    return true;
}

bool Stage::go(int to)
{
    if (to < 0 || to >= m_items.size())
        return false;
    put(to);
    return true;
}

void Stage::finish()
{
    m_turns.stop();
    m_items.clear();
    m_at = 0;
    m_player->stop();
    Q_EMIT turned();
}

void Stage::end()
{
    m_turns.stop();
    m_items.clear();
    m_at = 0;
    m_player->close();
    Q_EMIT turned();
}

void Stage::readTrouble()
{
    m_trouble.clear();
    Q_EMIT changed();
}
