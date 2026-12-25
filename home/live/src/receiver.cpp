#include "receiver.h"
#include <QDateTime>
#include <QElapsedTimer>

using namespace Qt::StringLiterals;

static QString nameOf(const Place &place) { return u"%1-%2"_s.arg(place.system).arg(place.frequency); }
static bool isAtsc(const Place &place) { return place.system == "ATSC"_L1; }

Receiver::Receiver(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<News>();
    m_thread = std::thread([this] { run(); });
}

Receiver::~Receiver()
{
    {
        const std::lock_guard lock(m_lock);
        m_quits = true;
        ++m_number;
    }
    m_changed.notify_all();
    m_thread.join();
}

void Receiver::give(Order order)
{
    {
        const std::lock_guard lock(m_lock);
        order.number = ++m_number;
        m_order = std::move(order);
    }
    m_changed.notify_all();
}

void Receiver::watch(const Place &place, int program, const std::shared_ptr<Store> &store)
{
    Order order;
    order.what = Watch;
    order.place = place;
    order.program = program;
    order.store = store;
    give(order);
}

void Receiver::search(QLocale::Territory country, bool everywhere, const QList<Place> &known)
{
    Order order;
    order.what = Search;
    order.country = country;
    order.everywhere = everywhere;
    order.known = known;
    give(order);
}

void Receiver::rest() { give({}); }

bool Receiver::pause(int number, int milliseconds)
{
    std::unique_lock lock(m_lock);
    return !m_changed.wait_for(lock, std::chrono::milliseconds(milliseconds), [&] { return !current(number); });
}

void Receiver::say(Trouble what)
{
    if (what != std::exchange(m_said, what))
        Q_EMIT trouble(what);
}

void Receiver::run()
{
    int done = 0;
    for (;;) {
        Order order;
        {
            std::unique_lock lock(m_lock);
            m_changed.wait(lock, [&] { return m_quits || m_order.number != done; });
            if (m_quits)
                return;
            order = m_order;
        }
        done = order.number;
        // Said again for each order, as whoever gave it starts without knowing.
        m_said.reset();
        if (order.what == Watch) {
            watching(order);
        } else if (order.what == Search) {
            look(order);
        } else {
            m_tuner.reset();
            m_mux.reset();
        }
    }
}

bool Receiver::open(int number)
{
    while (!m_tuner) {
        Tuner::Found found = Tuner::open();
        m_tuner = std::move(found.tuner);
        m_place = {};
        if (m_tuner)
            break;
        say(!found.any ? NoTuner : found.busy ? Busy : OtherKind);
        if (!pause(number, 1000))
            return false;
    }
    return true;
}

void Receiver::watching(const Order &order)
{
    Filter filter(order.program);
    QByteArray bytes(188 * 1024, 0);
    qsizetype left = 0;
    QElapsedTimer since, checked, told;
    int changes = 0;
    while (current(order.number)) {
        if (!m_tuner) {
            if (!open(order.number))
                return;
        }
        if (m_place != order.place) {
            m_mux = std::make_unique<Mux>(isAtsc(order.place), nameOf(order.place));
            m_place = order.place;
            left = 0;
            if (!m_tuner->tune(order.place)) {
                m_place = {};
                if (!m_tuner->there()) {
                    m_tuner.reset();
                    continue;
                }
            }
        }
        if (!since.isValid()) {
            since.start();
            checked.start();
            told.start();
        }
        const qint64 got = m_place == order.place ? m_tuner->read(bytes.data() + left, bytes.size() - left, 100) : 0;
        if (got < 0) { // Pulled out.
            m_tuner.reset();
            continue;
        }
        if (m_place != order.place && !pause(order.number, 500))
            return;
        // Whole packets. Should one be cut, the next is found by the byte that each begins with.
        qsizetype from = 0, have = left + got;
        while (from + packetSize <= have && bytes[from] != 0x47)
            ++from;
        const qsizetype whole = (have - from) / packetSize * packetSize;
        const QByteArrayView packets(bytes.constData() + from, whole);
        m_mux->add(packets);
        const auto parts = m_mux->parts(order.program);
        if (const QByteArray mine = filter.pick(packets, parts); !mine.isEmpty())
            order.store->add(mine, QDateTime::currentMSecsSinceEpoch());
        left = have - from - whole;
        std::memmove(bytes.data(), bytes.constData() + from + whole, size_t(left));

        if (checked.elapsed() > 500) {
            checked.restart();
            const bool locked = m_tuner->locked();
            // It takes a moment until it is there, and one that flickers is not to be told of each time.
            if (locked)
                since.restart();
            if (since.elapsed() > 4000)
                say(NoSignal);
            else if (locked)
                say(filter.encrypted() ? Encrypted : None);
        }
        if (told.elapsed() > 2000 && m_mux->changes() != changes) {
            told.restart();
            changes = m_mux->changes();
            Q_EMIT news({m_place, m_mux->knowsServices() ? m_mux->services() : QList<Service>(), m_mux->guides()});
        }
    }
}

void Receiver::look(const Order &order)
{
    if (!open(order.number))
        return;
    say(None);
    const QList<Place> places = order.known.isEmpty() ? plan::places(order.country, m_tuner->systems(), order.everywhere) : order.known;
    QByteArray bytes(188 * 1024, 0);
    qint64 foundAt = 0;
    // Whoever looks for channels is to hear of it, or the few that were found by then would become the list.
    const auto pulledOut = [this] {
        m_tuner.reset();
        m_said.reset();
        say(NoTuner);
    };
    for (int i = 0; i < places.size(); ++i) {
        Q_EMIT searching(i, int(places.size()));
        const Place &place = places[i];
        // DVB-T and DVB-T2 are tried one after the other, and only one of them can be there.
        if (place.frequency == foundAt)
            continue;
        m_mux = std::make_unique<Mux>(isAtsc(place), nameOf(place));
        m_place = {};
        if (!m_tuner->tune(place)) {
            if (!m_tuner->there())
                return pulledOut();
            continue;
        }
        QElapsedTimer since;
        since.start();
        bool locked = false;
        while (!locked && since.elapsed() < patience.signal) {
            if (!pause(order.number, 50))
                return;
            locked = m_tuner->locked();
            if (!m_tuner->there())
                return pulledOut();
        }
        if (!locked)
            continue;
        m_place = place;
        since.restart();
        qsizetype left = 0;
        // The names come at once, the numbers within ten seconds, and the guide for the next hours in
        // about as long. What comes later is read while someone watches, and by the search for the guide.
        const auto enough = [&] {
            const qint64 time = since.elapsed();
            return order.known.isEmpty() ? time > patience.numbers || (m_mux->knowsNumbers() && time > patience.names) : time > patience.guide;
        };
        while (!enough()) {
            if (!current(order.number))
                return;
            const qint64 got = m_tuner->read(bytes.data() + left, bytes.size() - left, 100);
            if (got < 0)
                return pulledOut();
            const qsizetype have = left + got;
            qsizetype from = 0;
            while (from + packetSize <= have && bytes[from] != 0x47)
                ++from;
            const qsizetype whole = (have - from) / packetSize * packetSize;
            m_mux->add(QByteArrayView(bytes.constData() + from, whole));
            left = have - from - whole;
            std::memmove(bytes.data(), bytes.constData() + from + whole, size_t(left));
        }
        const QList<Service> services = m_mux->knowsServices() ? m_mux->services() : m_mux->nameless();
        if (!services.isEmpty()) {
            foundAt = place.frequency;
            Q_EMIT news({place, services, m_mux->guides()});
        }
    }
    if (current(order.number))
        Q_EMIT searching(int(places.size()), int(places.size()));
}
