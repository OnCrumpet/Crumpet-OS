// The tuner itself: hands over the bytes of one frequency.
#pragma once
#include "plan.h"
#include <memory>

class Tuner
{
public:
    virtual ~Tuner() = default;
    /// What it can receive: "ATSC", "DVBT", "DVBT2".
    virtual QStringList systems() const = 0;
    /// Goes to a frequency, and does not wait until something is there.
    virtual bool tune(const Place &place) = 0;
    virtual bool locked() = 0;
    /// False once it was pulled out.
    virtual bool there() = 0;
    /// Up to SIZE bytes, 0 when none came within WAIT milliseconds, and -1 when it was pulled out.
    virtual qint64 read(char *to, qint64 size, int wait) = 0;

    struct Found {
        bool any = false;   // one is plugged in
        bool busy = false;  // another program uses it
        bool other = false; // for a kind of television that this app does not know
        std::unique_ptr<Tuner> tuner;
    };
    /// Opens the first free one.
    static Found open();
    /// Whether there is one, without opening it.
    static bool plugged();
};
