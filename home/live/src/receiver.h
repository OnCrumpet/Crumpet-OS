// Works the tuner, in a thread of its own: watches one channel, or looks for all of them.
#pragma once
#include "filter.h"
#include "store.h"
#include "tuner.h"
#include <QObject>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

/// What was learned about one frequency.
struct News {
    Place place;
    QList<Service> services;
    QHash<QString, Guide> guides;
};
Q_DECLARE_METATYPE(News)

class Receiver : public QObject
{
    Q_OBJECT
public:
    explicit Receiver(QObject *parent = nullptr);
    ~Receiver() override;
    void watch(const Place &place, int program, const std::shared_ptr<Store> &store);
    /// Looks for channels. With KNOWN places it goes through those alone, and longer, for their guide.
    /// EVERYWHERE and COUNTRY: see plan.h.
    void search(QLocale::Territory country, bool everywhere, const QList<Place> &known = {});
    /// Lets go of the tuner.
    void rest();
    enum Trouble { None, NoTuner, Busy, OtherKind, NoSignal, Encrypted };
    Q_ENUM(Trouble)
    /// In milliseconds: how long to wait for a signal, and to listen where there is one: at least, until the
    /// numbers are known, at most, and for the guide. The tests have less patience.
    struct Patience { int signal = 2500, names = 6000, numbers = 12000, guide = 25000; } patience;
Q_SIGNALS:
    void trouble(Receiver::Trouble what);
    void news(const News &news);
    /// How far the search is, and with AT == COUNT that it has ended.
    void searching(int at, int count);
private:
    enum What { Rest, Watch, Search };
    struct Order {
        What what = Rest;
        Place place;
        int program = 0;
        std::shared_ptr<Store> store;
        QLocale::Territory country = QLocale::AnyTerritory;
        bool everywhere = false;
        QList<Place> known;
        int number = 0;
    };
    void give(Order order);
    void run();
    /// Both return when there is something else to do.
    void watching(const Order &order);
    void look(const Order &order);
    bool open(int number);
    bool pause(int number, int milliseconds);
    bool current(int number) const { return number == m_number; }
    void say(Trouble what);

    std::mutex m_lock;
    std::condition_variable m_changed;
    Order m_order;
    std::atomic<int> m_number = 0;
    std::atomic<bool> m_quits = false;
    // Only for the thread:
    std::unique_ptr<Tuner> m_tuner;
    std::unique_ptr<Mux> m_mux;
    Place m_place;
    std::optional<Trouble> m_said;
    std::thread m_thread;
};
