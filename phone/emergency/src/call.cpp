// emergency-call: finds out which numbers reach help here, and calls them. It needs ModemManager on the
// system bus and nothing else: no session, no PIN, no SIM card, nothing that is locked or kept.
// README.md says what it prints.
#include "numbers.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <systemd/sd-bus.h>
#include <unistd.h>
#include <utility>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

static constexpr auto service = "org.freedesktop.ModemManager1";
static constexpr auto modemInterface = "org.freedesktop.ModemManager1.Modem";
static constexpr auto voiceInterface = "org.freedesktop.ModemManager1.Modem.Voice";
static constexpr auto callInterface = "org.freedesktop.ModemManager1.Call";

/// How long someone may have to wait for a modem that is still starting, and for one to switch itself on.
static constexpr auto patience = 20s, switchOn = 15s;

// From ModemManager's MMModemState, MMCallState and MMCallStateReason.
enum ModemState { Locked = 2, Disabled = 3, Enabled = 6, Registered = 8 };
enum CallState { Unknown = 0, Dialing = 1, Ringing = 2, Active = 4, Held = 5, Terminated = 7 };
enum Reason { None = 0, Started = 1, Failed = 6 };

struct Error {
    sd_bus_error e = SD_BUS_ERROR_NULL;
    ~Error() { sd_bus_error_free(&e); }
};
struct Message {
    sd_bus_message *m = nullptr;
    ~Message() { sd_bus_message_unref(m); }
};

struct Modem {
    std::string path, sim;
    int state = 0;
    bool voice = false, onlyEmergency = true;
    std::string code; // of the network
    std::vector<std::string> calls;
};

static sd_bus *bus = nullptr;
static bool noAnswer = false; ///< ModemManager was asked and kept quiet. That says nothing about a call: it may go on.

static bool unsure = false; ///< The call that was followed last may still go on, though ModemManager knows it no more.

static int heard(int r)
{
    noAnswer |= r == -ETIMEDOUT;
    return r;
}

static void say(const std::string &line)
{
    // Whoever listened may be gone. The call goes on.
    std::puts(line.c_str());
    std::fflush(stdout);
}

static std::vector<std::string> strings(const std::string &path, const char *interface, const char *name)
{
    Error error;
    char **list = nullptr;
    std::vector<std::string> all;
    if (sd_bus_get_property_strv(bus, service, path.c_str(), interface, name, &error.e, &list) < 0)
        return all;
    for (char **one = list; one && *one; ++one) {
        all.emplace_back(*one);
        free(*one);
    }
    free(list);
    return all;
}

static std::string string(const std::string &path, const char *interface, const char *name)
{
    Error error;
    char *value = nullptr;
    if (heard(sd_bus_get_property_string(bus, service, path.c_str(), interface, name, &error.e, &value)) < 0)
        return {};
    std::string text = value;
    free(value);
    return text;
}

static int number(const std::string &path, const char *interface, const char *name, int otherwise)
{
    Error error;
    int value = otherwise;
    return heard(sd_bus_get_property_trivial(bus, service, path.c_str(), interface, name, &error.e, 'i', &value)) < 0 ? otherwise : value;
}

/// Goes through a{sv}, and lets `read` have each value. What it does not read is left out.
static int each(sd_bus_message *m, const std::function<int(const char *name, const char *type)> &read)
{
    int r = sd_bus_message_enter_container(m, 'a', "{sv}");
    while (r >= 0 && (r = sd_bus_message_enter_container(m, 'e', "sv")) > 0) {
        const char *name = nullptr, *type = nullptr;
        if ((r = sd_bus_message_read(m, "s", &name)) < 0 || (r = sd_bus_message_peek_type(m, nullptr, &type)) < 0 || (r = sd_bus_message_enter_container(m, 'v', type)) < 0)
            return r;
        if ((r = read(name, type)) == 0)
            r = sd_bus_message_skip(m, type);
        if (r < 0 || (r = sd_bus_message_exit_container(m)) < 0 || (r = sd_bus_message_exit_container(m)) < 0)
            return r;
    }
    return r < 0 ? r : sd_bus_message_exit_container(m);
}

/// The modems there are, those that see their network first.
static std::vector<Modem> modems()
{
    std::vector<Modem> all;
    Error error;
    Message reply;
    if (heard(sd_bus_call_method(bus, service, "/org/freedesktop/ModemManager1", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", &error.e, &reply.m, "")) < 0)
        return all;
    sd_bus_message *m = reply.m;
    if (sd_bus_message_enter_container(m, 'a', "{oa{sa{sv}}}") < 0)
        return all;
    while (sd_bus_message_enter_container(m, 'e', "oa{sa{sv}}") > 0) {
        Modem modem;
        const char *path = nullptr;
        if (sd_bus_message_read(m, "o", &path) < 0 || sd_bus_message_enter_container(m, 'a', "{sa{sv}}") < 0)
            return all;
        modem.path = path;
        while (sd_bus_message_enter_container(m, 'e', "sa{sv}") > 0) {
            const char *interface = nullptr;
            if (sd_bus_message_read(m, "s", &interface) < 0)
                return all;
            const bool main = !std::strcmp(interface, modemInterface), voice = !std::strcmp(interface, voiceInterface),
                       network = !std::strcmp(interface, "org.freedesktop.ModemManager1.Modem.Modem3gpp");
            modem.voice |= voice;
            const int r = each(m, [&](const char *name, const char *type) {
                const char *text = nullptr;
                if (main && !std::strcmp(name, "State") && !std::strcmp(type, "i"))
                    return sd_bus_message_read(m, "i", &modem.state);
                if ((main && !std::strcmp(name, "Sim") && !std::strcmp(type, "o")) || (network && !std::strcmp(name, "OperatorCode") && !std::strcmp(type, "s"))) {
                    const int r = sd_bus_message_read(m, type, &text);
                    if (r > 0)
                        (main ? modem.sim : modem.code) = text;
                    return r;
                }
                if (voice && !std::strcmp(name, "EmergencyOnly") && !std::strcmp(type, "b")) {
                    int only = 1;
                    const int r = sd_bus_message_read(m, "b", &only);
                    modem.onlyEmergency = only;
                    return r;
                }
                if (voice && !std::strcmp(name, "Calls") && !std::strcmp(type, "ao")) {
                    int r = sd_bus_message_enter_container(m, 'a', "o");
                    while (r >= 0 && (r = sd_bus_message_read(m, "o", &text)) > 0)
                        modem.calls.emplace_back(text);
                    if (r >= 0)
                        r = sd_bus_message_exit_container(m);
                    return r < 0 ? r : 1;
                }
                return 0;
            });
            if (r < 0 || sd_bus_message_exit_container(m) < 0)
                return all;
        }
        if (sd_bus_message_exit_container(m) < 0 || sd_bus_message_exit_container(m) < 0)
            return all;
        if (modem.sim == "/")
            modem.sim.clear();
        if (modem.voice)
            all.push_back(modem);
    }
    std::stable_sort(all.begin(), all.end(), [](const Modem &a, const Modem &b) { return a.state > b.state; });
    return all;
}

static std::string setting(const char *name, const char *usual)
{
    // For the tests. Somebody who can set it for this program can as well call without it.
    const char *set = std::getenv(name);
    return set ? set : usual;
}

static Place placeOf(const std::vector<Modem> &all)
{
    static const std::string list = setting("CRUMPET_NETWORKS", "/usr/share/mobile-broadband-provider-info/serviceproviders.xml");
    Place place;
    const auto add = [](std::vector<std::string> &to, const std::vector<std::string> &more) {
        for (const auto &one : more)
            if (std::find(to.begin(), to.end(), one) == to.end())
                to.push_back(one);
    };
    for (const Modem &modem : all) {
        add(place.network, countriesOf(modem.code, list));
        if (modem.sim.empty())
            continue;
        place.hasSim = true;
        add(place.sim, strings(modem.sim, "org.freedesktop.ModemManager1.Sim", "EmergencyNumbers"));
        add(place.home, countriesOf(string(modem.sim, "org.freedesktop.ModemManager1.Sim", "OperatorIdentifier"), list));
    }
    if (const auto country = countryOfLanguage(setting("CRUMPET_LANGUAGE", "/etc/locale.conf")); !country.empty())
        add(place.home, {country});
    return place;
}

// --- Calls

struct Call {
    std::string path, number;
    int state = Unknown;
};

/// The emergency call that is going on. Others are nobody's business here.
static Call current(const std::vector<Modem> &all, const Place &place)
{
    for (const Modem &modem : all)
        for (const auto &path : modem.calls) {
            const int state = number(path, callInterface, "State", Terminated);
            const std::string who = string(path, callInterface, "Number");
            // 2: it goes out. A call from such a number is an ordinary one.
            if (state > Unknown && state < Terminated && number(path, callInterface, "Direction", 0) == 2 && isEmergency(who, place))
                return {path, who, state};
        }
    return {};
}

static std::string words(const Call &call)
{
    switch (call.state) {
    case Unknown:
    case Dialing: return "dialing " + call.number;
    case Ringing: return "ringing " + call.number;
    default: return "active " + call.number;
    }
}

/// Where a `call` that is running hears that the person wants no more of it. Without this it could take the end
/// of a call that was still dialling for a refusal, and try the next number.
static int stopSocket = -1;
static bool stopped = false;
static std::string endedElsewhere; ///< The call that the one who said so ends itself. Asked twice, one of both is refused.

/// In the person's own folder, which no sandboxed app and nobody else can reach: whoever could write here could stop
/// every call for help. Before anyone is signed in it is the system's.
static bool stopAddress(sockaddr_un &address)
{
    const char *folder = std::getenv("XDG_RUNTIME_DIR");
    if (!folder || !*folder) {
        if (getuid() != 0)
            return false;
        folder = "/run";
    }
    address = {};
    address.sun_family = AF_UNIX;
    return std::snprintf(address.sun_path, sizeof address.sun_path, "%s/crumpet-emergency-call", folder) < int(sizeof address.sun_path);
}

static void listenForStop()
{
    sockaddr_un address;
    if (!stopAddress(address))
        return;
    const auto *to = reinterpret_cast<const sockaddr *>(&address);
    stopSocket = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (stopSocket < 0)
        return;
    // Another one that runs for the same call may have it. That one hangs up for both. One that was killed left its file.
    const int other = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (other >= 0) {
        if (connect(other, to, sizeof address) < 0 && errno == ECONNREFUSED)
            unlink(address.sun_path);
        close(other);
    }
    const mode_t before = umask(0177);
    if (bind(stopSocket, to, sizeof address) < 0 && errno != EADDRINUSE)
        std::perror("bind");
    umask(before);
}

static void askToStop(const std::string &ending)
{
    sockaddr_un address;
    const int from = stopAddress(address) ? socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0) : -1;
    if (from >= 0) {
        sendto(from, ending.data(), ending.size(), 0, reinterpret_cast<const sockaddr *>(&address), sizeof address);
        close(from);
    }
}

/// What ModemManager said about one call since it was asked for it.
struct Told {
    std::string path;
    int state = Unknown, reason = None;
    bool gone = false, answered = false, refused = false;
};

static int onSignal(sd_bus_message *m, void *data, sd_bus_error *)
{
    auto *told = static_cast<Told *>(data);
    if (sd_bus_message_is_signal(m, callInterface, "StateChanged")) {
        int before, now;
        uint32_t why;
        if (told->path == sd_bus_message_get_path(m) && sd_bus_message_read(m, "iiu", &before, &now, &why) >= 0) {
            told->state = now;
            told->reason = int(why);
        }
    } else if (sd_bus_message_is_signal(m, voiceInterface, "CallDeleted")) {
        const char *path = nullptr;
        if (sd_bus_message_read(m, "o", &path) >= 0 && told->path == path)
            told->gone = true;
    } else if (sd_bus_message_is_signal(m, "org.freedesktop.DBus", "NameOwnerChanged")) {
        told->gone = true; // ModemManager itself ended, and what it knew of the call with it.
    }
    return 0;
}

static int onStarted(sd_bus_message *m, void *data, sd_bus_error *)
{
    auto *told = static_cast<Told *>(data);
    told->answered = true;
    told->refused = sd_bus_message_is_method_error(m, nullptr);
    if (told->refused && sd_bus_message_get_errno(m) == ETIMEDOUT)
        unsure = true;
    if (told->refused)
        std::fprintf(stderr, "Start: %s\n", sd_bus_message_get_error(m)->message);
    return 0;
}

/// Asks something of a call that the modem itself has to answer. False if it said no, or nothing.
static bool ask(const std::string &path, const char *what, const char *tone = nullptr)
{
    Error error;
    Message message, reply;
    if (sd_bus_message_new_method_call(bus, &message.m, service, path.c_str(), callInterface, what) < 0 || (tone && sd_bus_message_append(message.m, "s", tone) < 0))
        return false;
    if (heard(sd_bus_call(bus, message.m, std::chrono::microseconds(20s).count(), &error.e, &reply.m)) >= 0)
        return true;
    std::fprintf(stderr, "%s: %s\n", what, error.e.message);
    return false;
}

/// Asks a service that helps with a call, but is not needed for it. Only if it runs already: before the phone's own files
/// are unlocked these two can't start yet, and the bus would let the call wait for them.
static void askIfThere(const char *service, const char *path, const char *interface, const char *what, sd_bus_message **reply, const char *types, ...)
{
    Error error;
    Message message;
    if (sd_bus_message_new_method_call(bus, &message.m, service, path, interface, what) < 0 || sd_bus_message_set_auto_start(message.m, 0) < 0)
        return;
    va_list values;
    va_start(values, types);
    const int r = sd_bus_message_appendv(message.m, types, values);
    va_end(values);
    if (r >= 0 && sd_bus_call(bus, message.m, 0, &error.e, reply) < 0)
        std::fprintf(stderr, "%s: %s\n", what, error.e.message);
}

/// Waits until something was said, and deals with it. False if the bus is gone.
static bool listen(std::chrono::milliseconds limit)
{
    const auto deal = [] {
        int r;
        while ((r = sd_bus_process(bus, nullptr)) > 0) { }
        return r == 0;
    };
    if (!deal())
        return false;
    uint64_t due = UINT64_MAX; // Of an answer that is waited for.
    sd_bus_get_timeout(bus, &due);
    timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    const uint64_t here = uint64_t(now.tv_sec) * 1000000 + now.tv_nsec / 1000;
    if (due != UINT64_MAX)
        limit = std::min(limit, std::chrono::milliseconds(due > here ? (due - here) / 1000 + 1 : 0));
    pollfd both[] = {{sd_bus_get_fd(bus), short(sd_bus_get_events(bus)), 0}, {stopSocket, POLLIN, 0}};
    poll(both, 2, int(limit.count()));
    char path[256];
    if (const ssize_t size = stopSocket >= 0 ? recv(stopSocket, path, sizeof path, 0) : -1; size >= 0) {
        stopped = true;
        endedElsewhere.assign(path, size);
    }
    return deal();
}

/// Stays with a call until it is over. False if it never got out of the phone.
static bool stay(Told &told, const std::string &number)
{
    std::string last;
    unsure = false;
    bool went = false, ending = false;
    auto asks = Clock::time_point::max();
    for (auto looked = Clock::now();;) {
        if (const auto line = words({told.path, number, told.state}); told.state > Unknown && told.state < Terminated && line != last) {
            say(line);
            last = line;
        }
        went |= told.state >= Ringing && told.state < Terminated;
        if (stopped && !ending && told.state > Unknown) {
            ending = true;
            // The other one may not have come to it.
            asks = Clock::now() + (told.path == endedElsewhere ? 5s : 0s);
        }
        if (Clock::now() >= asks && told.state != Terminated && !told.gone) {
            noAnswer = false;
            unsure = !ask(told.path, "Hangup");
            asks = noAnswer ? Clock::now() + 1s : Clock::time_point::max();
        }
        if (told.gone || told.state == Terminated) {
            // ModemManager stopped, or forgot the call before it was over. The modem may still have it.
            unsure |= told.state > Unknown && told.state < Terminated;
            // Someone else may have started it: KDE's telephone does so with every new call. Then our own
            // wish was refused, and only the reason tells.
            // One that ended while it was still dialling never reached anybody, whatever the modem said to the wish: many
            // say yes first and learn of the network's no later. Somebody who hung up in another program in that moment
            // gets a second call too. That is the smaller harm.
            return went || stopped;
        }
        if (told.answered && told.refused && told.state == Unknown)
            return false;
        if (!listen(1s)) {
            unsure |= told.state > Unknown;
            return went;
        }
        // A word can be missed, so it is asked as well.
        if (Clock::now() - looked > 5s) {
            noAnswer = false;
            const int state = ::number(told.path, callInterface, "State", -1);
            looked = Clock::now();
            if (state < 0)
                told.gone |= !noAnswer;
            else if (state > Unknown)
                told.state = state;
        }
    }
}

static int ended()
{
    if (unsure)
        say("unconfirmed");
    say("ended");
    return 0;
}

/// Switches a modem on that somebody switched off, for example with the flight mode.
static void wake(const Modem &modem)
{
    if (modem.state < Disabled || modem.state >= Enabled)
        return; // On, or it has no usable SIM card: then it can't be, and takes emergency calls as it is.
    askIfThere("org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager", "org.freedesktop.DBus.Properties", "Set", nullptr, "ssv",
               "org.freedesktop.NetworkManager", "WwanEnabled", "b", 1);
    Error error;
    Message ask, reply;
    if (sd_bus_message_new_method_call(bus, &ask.m, service, modem.path.c_str(), modemInterface, "Enable") < 0 || sd_bus_message_append(ask.m, "b", 1) < 0)
        return;
    if (sd_bus_call(bus, ask.m, std::chrono::microseconds(switchOn).count(), &error.e, &reply.m) < 0)
        std::fprintf(stderr, "Enable: %s\n", error.e.message);
}

/// One try with one modem. False if it did not get out of the phone.
static bool tryCall(const Modem &modem, const std::string &number)
{
    Told told;
    sd_bus_slot *states = nullptr, *deleted = nullptr, *owner = nullptr, *start = nullptr;
    // Listened to before there is a call, so that nothing is missed.
    sd_bus_match_signal(bus, &states, service, nullptr, callInterface, "StateChanged", onSignal, &told);
    sd_bus_match_signal(bus, &deleted, service, modem.path.c_str(), voiceInterface, "CallDeleted", onSignal, &told);
    sd_bus_add_match(bus, &owner, "type='signal',sender='org.freedesktop.DBus',member='NameOwnerChanged',arg0='org.freedesktop.ModemManager1'", onSignal, &told);

    bool worked = false;
    Error error;
    Message reply;
    const char *path = nullptr;
    if (sd_bus_call_method(bus, service, modem.path.c_str(), voiceInterface, "CreateCall", &error.e, &reply.m, "a{sv}", 1, "number", "s", number.c_str()) < 0
        || sd_bus_message_read(reply.m, "o", &path) < 0) {
        std::fprintf(stderr, "CreateCall: %s\n", error.e.message ? error.e.message : "no call");
    } else {
        told.path = path;
        // A modem may say yes only once it has dialled, and that can take long.
        Message ask;
        if (sd_bus_message_new_method_call(bus, &ask.m, service, path, callInterface, "Start") >= 0
            && sd_bus_call_async(bus, &start, ask.m, onStarted, &told, std::chrono::microseconds(120s).count()) >= 0)
            worked = stay(told, number);
        if (!told.gone) {
            Error ignored;
            sd_bus_call_method(bus, service, modem.path.c_str(), voiceInterface, "DeleteCall", &ignored.e, nullptr, "o", path);
        }
    }
    for (auto *slot : {states, deleted, owner, start})
        sd_bus_slot_unref(slot);
    return worked;
}

static int call(const std::string &typed)
{
    listenForStop();
    std::vector<Modem> all = modems();
    Place place = placeOf(all);
    // A modem that is off, starting or still looking for a network does not say which country this is. One that is not
    // there yet does not say what is on the SIM card either. It is only switched on for a number that helps somewhere.
    const auto asleep = [&] { return all.empty() || std::any_of(all.begin(), all.end(), [](const Modem &one) { return one.state >= 0 && one.state < Registered && one.state != Locked; }); };
    std::string wanted = plain(typed);
    if (const bool unsure = isSomewhere(typed) ? asleep() : all.empty(); !isEmergency(typed, place)) {
        // One that is on finds a network in this time, or there is none for its SIM card.
        const bool on = std::any_of(all.begin(), all.end(), [](const Modem &one) { return one.state >= Enabled; });
        const auto until = Clock::now() + (on ? std::min<Clock::duration>(patience, 8s) : Clock::duration(patience));
        for (bool woken = false; unsure && !stopped && Clock::now() < until && place.network.empty() && !isEmergency(typed, place); place = placeOf(all = modems())) {
            if (!all.empty() && !std::exchange(woken, true))
                for (Modem &modem : all)
                    wake(modem);
            if (!listen(500ms))
                break;
        }
        if (stopped) {
            say("ended");
            return 0;
        }
        // It helps somewhere, and nobody can say whether here. Then it is the number that works everywhere.
        if (!isEmergency(typed, place) && unsure && isSomewhere(typed) && place.network.empty())
            wanted = "112";
        if (!isEmergency(wanted, place)) {
            say("failed not-an-emergency-number");
            return 2;
        }
    }
    for (const auto until = Clock::now() + patience; all.empty() && !stopped && Clock::now() < until; all = modems())
        if (!listen(500ms))
            break;
    if (stopped) {
        say("ended");
        return 0;
    }
    if (all.empty()) {
        say("failed no-modem");
        return 3;
    }
    place = placeOf(all);

    // Asked twice, such as by a page that started again: it is the same call.
    if (const Call there = current(all, place); !there.path.empty()) {
        Told told;
        told.path = there.path;
        told.state = there.state;
        told.answered = true;
        sd_bus_match_signal(bus, nullptr, service, nullptr, callInterface, "StateChanged", onSignal, &told);
        stay(told, there.number);
        return ended();
    }
    // Any other call has to make room.
    for (const Modem &modem : all)
        for (const auto &path : modem.calls)
            if (number(path, callInterface, "State", Terminated) != Terminated)
                ask(path, "Hangup");

    // A phone must not sleep in the middle of it. Held for as long as this runs.
    Message sleepless;
    askIfThere("org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager", "Inhibit", &sleepless.m, "ssss", "sleep:idle", "Crumpet OS",
               "An emergency call", "block");

    for (Modem &modem : all)
        wake(modem);
    all = modems();
    for (const std::string &number : {std::string(), std::string("112")})
        for (const Modem &modem : all) {
            listen(0ms);
            if (stopped) {
                say("ended");
                return 0;
            }
            place.onlyEmergency = modem.onlyEmergency;
            const std::string dial = number.empty() ? dialled(wanted, place) : number;
            if (!number.empty() && dialled(wanted, place) == number)
                continue; // That was tried.
            if (tryCall(modem, dial) || stopped)
                return ended();
        }
    say(all.empty() ? "failed no-modem" : "failed refused");
    return 3;
}

int main(int argc, char **argv)
{
    const std::string what = argc > 1 ? argv[1] : "", typed = argc > 2 ? argv[2] : "";
    const bool numbered = what == "may" || what == "call" || what == "tone";
    if (argc != (numbered ? 3 : 2) || (!numbered && what != "numbers" && what != "state" && what != "hang-up")) {
        std::fputs("emergency-call numbers | may NUMBER | call NUMBER | tone KEY | state | hang-up\n", stderr);
        return 64;
    }
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGHUP, SIG_IGN);
    // Without a bus it still knows the numbers.
    const bool connected = sd_bus_open_system(&bus) >= 0;
    // Nobody in need waits for a service that hangs. What a modem has to do gets longer.
    sd_bus_set_method_call_timeout(bus, std::chrono::microseconds(5s).count());
    const auto all = connected ? modems() : std::vector<Modem>();
    int result = 0;
    if (what == "numbers") {
        for (const auto &one : numbersFor(placeOf(all)))
            say(one);
    } else if (what == "may") {
        result = isEmergency(typed, placeOf(all)) ? 0 : 1;
    } else if (what == "call") {
        if (connected)
            result = call(typed);
        else {
            const bool may = isEmergency(typed, placeOf(all));
            say(may ? "failed no-modem" : "failed not-an-emergency-number");
            result = may ? 3 : 2;
        }
    } else {
        const Call there = connected ? current(all, placeOf(all)) : Call();
        if (what == "tone") {
            // Some of those who answer ask for a key, when somebody can't speak.
            if (typed.size() == 1 && std::strchr("0123456789*#", typed[0]) && !there.path.empty())
                ask(there.path, "SendDtmf", typed.c_str());
            else
                result = 1;
        } else if (what == "state")
            say(there.path.empty() ? "none" : words(there));
        else {
            askToStop(there.path);
            // ModemManager counts a call as over also when the modem refused to end it. Only this answer tells.
            if (!connected || noAnswer || (!there.path.empty() && !ask(there.path, "Hangup")))
                result = 1;
        }
    }
    sd_bus_flush_close_unref(bus);
    return result;
}
