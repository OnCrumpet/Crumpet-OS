// Which numbers count. Nothing here can call anybody.
#include "numbers.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>

using Strings = std::vector<std::string>;
static int wrong = 0;

static void check(bool right, const char *what)
{
    if (!right) {
        std::fprintf(stderr, "WRONG: %s\n", what);
        ++wrong;
    }
}
#define CHECK(x) check(x, #x)

static Place in(const char *country, bool hasSim = true)
{
    Place place;
    place.network = {country};
    place.hasSim = hasSim;
    return place;
}

int main()
{
    // The two that work on every phone, wherever it is and whatever it knows.
    for (const Place &place : {Place(), in("CA"), in("DE"), in("JP"), in("XX")}) {
        CHECK(isEmergency("112", place) && isEmergency("911", place));
        for (const char *other : {"", "1", "0", "411", "5550123", "613-555-0123", "+112", "112#", "*112", "91", "9111", "1120", "٩١١"})
            check(!isEmergency(other, place), other);
    }
    CHECK(isEmergency("9 1-1", Place()));

    CHECK(isSomewhere("999") && isSomewhere("000") && isSomewhere("15") && !isSomewhere("1234") && !isSomewhere("555012") && !isSomewhere(""));

    // Each country's own, as libphonenumber knows them.
    CHECK(isEmergency("999", in("GB")) && !isEmergency("999", in("CA")));
    CHECK(isEmergency("110", in("DE")) && isEmergency("119", in("JP")) && isEmergency("000", in("AU")) && isEmergency("15", in("FR")));
    Place away = in("FR");
    away.home = {"GB"};
    CHECK(isEmergency("999", away)); // Somebody from there types what they know.

    CHECK(numbersFor(in("CA")).front() == "911");
    CHECK(numbersFor(in("DE")) == (Strings{"112", "110", "911"}));
    CHECK(numbersFor(in("GB")) == (Strings{"112", "999", "911"}));
    CHECK(numbersFor(away).front() == "112" && numbersFor(Place()) == (Strings{"112", "911"}) && numbersFor(in("XX")) == (Strings{"112", "911"}));

    // Those of the SIM card, and those for a phone without one.
    Place card = in("CA");
    card.sim = {"555012"};
    CHECK(isEmergency("555012", card) && numbersFor(card).back() == "555012");
    CHECK(!isEmergency("08", in("CA")) && isEmergency("08", in("CA", false)));

    // What ModemManager would refuse without a network becomes 112.
    Place lost = in("GB");
    CHECK(dialled("999", lost) == "112" && dialled("911", lost) == "911" && dialled("9-1-1", lost) == "911");
    lost.hasSim = false;
    CHECK(dialled("999", lost) == "999" && dialled("15", lost) == "112");
    lost.onlyEmergency = false;
    CHECK(dialled("15", lost) == "15");
    CHECK(dialled("555012", card) == "555012");

    char name[] = "/tmp/emergency-XXXXXX";
    const int made = mkstemp(name);
    CHECK(made >= 0);
    std::ofstream(name) << "<country code=\"gb\">\n<network-id mcc=\"234\" mnc=\"10\"/>\n</country>\n<country code=\"gg\">\n"
                           "<network-id mcc=\"234\" mnc=\"55\"/>\n<network-id mcc=\"234\" mnc=\"50\"/>\n</country>\n<country code=\"ca\"><network-id mcc=\"302\" mnc=\"720\"/>\n";
    CHECK(countriesOf("23410", name) == (Strings{"GB", "GG"}) && countriesOf("302720", name) == Strings{"CA"});
    CHECK(countriesOf("", name).empty() && countriesOf("999", name).empty() && countriesOf("302", "/nowhere").empty());
    const auto language = [&](const char *text) {
        std::ofstream(name) << text;
        return countryOfLanguage(name);
    };
    CHECK(language("LC_TIME=de_DE.UTF-8\nLANG=fr_CA.UTF-8\n") == "CA" && language("LANG=C.UTF-8\n").empty() && language("LANG=en_\n").empty());
    CHECK(language("").empty() && countryOfLanguage("/nowhere").empty());
    std::remove(name);
    return wrong ? 1 : 0;
}
