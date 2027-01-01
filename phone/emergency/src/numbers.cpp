#include "numbers.h"
#include <algorithm>
#include <set>
#include <fstream>
#include <phonenumbers/phonenumberutil.h>
#include <phonenumbers/shortnumberinfo.h>

using Strings = std::vector<std::string>;

static bool in(const Strings &all, const std::string &one)
{
    return std::find(all.begin(), all.end(), one) != all.end();
}

// These two work on every phone everywhere, and the others on one without a SIM card (3GPP TS 22.101, 10.1).
// ModemManager has the same lists, and refuses what is not in them while there is no network.
static const Strings always = {"112", "911"};
static const Strings withoutSim = {"000", "08", "110", "999", "118", "119"};

static const i18n::phonenumbers::ShortNumberInfo &known()
{
    static const i18n::phonenumbers::ShortNumberInfo info;
    return info;
}

std::string plain(const std::string &typed)
{
    std::string number;
    for (const char c : typed) {
        if (c >= '0' && c <= '9')
            number += c;
        else if (c != ' ' && c != '-')
            return {};
    }
    // A SIM card has room for six digits.
    return number.size() >= 2 && number.size() <= 6 ? number : std::string();
}

bool isEmergency(const std::string &typed, const Place &place)
{
    const std::string number = plain(typed);
    if (number.empty())
        return false;
    if (in(always, number) || in(place.sim, number) || (!place.hasSim && in(withoutSim, number)))
        return true;
    for (const auto *countries : {&place.network, &place.home})
        for (const auto &country : *countries)
            if (known().IsEmergencyNumber(number, country))
                return true;
    return false;
}

bool isSomewhere(const std::string &typed)
{
    std::set<std::string> countries;
    i18n::phonenumbers::PhoneNumberUtil::GetInstance()->GetSupportedRegions(&countries);
    const std::string number = plain(typed);
    return !number.empty() && (in(withoutSim, number) || std::any_of(countries.begin(), countries.end(), [&](const auto &country) { return known().IsEmergencyNumber(number, country); }));
}

std::vector<std::string> numbersFor(const Place &place)
{
    Strings numbers;
    const auto add = [&](const std::string &number) {
        if (!number.empty() && !in(numbers, number))
            numbers.push_back(number);
    };
    const Strings &here = place.network.empty() ? place.home : place.network;
    if (!here.empty()) {
        // Where 911 is an emergency number, it is the one that people know.
        const std::string &country = here.front();
        if (known().IsEmergencyNumber("911", country))
            add("911");
        add("112");
        for (int digits = 2, end = 100; digits <= 3; ++digits, end *= 10)
            for (int i = 0; i < end; ++i) {
                std::string number = std::to_string(i);
                number.insert(0, digits - number.size(), '0');
                if (known().IsEmergencyNumber(number, country))
                    add(number);
            }
    }
    for (const auto &number : always)
        add(number);
    for (const auto &number : place.sim)
        add(plain(number));
    return numbers;
}

std::string dialled(const std::string &typed, const Place &place)
{
    const std::string number = plain(typed);
    if (!place.onlyEmergency || in(always, number) || in(place.sim, number) || (!place.hasSim && in(withoutSim, number)))
        return number;
    return "112";
}

std::vector<std::string> countriesOf(const std::string &code, const std::string &list)
{
    Strings countries;
    if (code.size() < 3)
        return countries;
    std::ifstream file(list);
    const std::string wanted = "mcc=\"" + code.substr(0, 3) + '"', opens = "<country code=\"";
    std::string line, country;
    while (std::getline(file, line)) {
        if (const auto at = line.find(opens); at != std::string::npos) {
            country = line.substr(at + opens.size(), 2);
            std::transform(country.begin(), country.end(), country.begin(), [](char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; });
        }
        if (line.find(wanted) != std::string::npos && !in(countries, country))
            countries.push_back(country);
    }
    return countries;
}

std::string countryOfLanguage(const std::string &path)
{
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.rfind("LANG=", 0) != 0)
            continue;
        const auto at = line.find('_');
        if (at == std::string::npos || line.size() < at + 3)
            return {};
        const std::string country = line.substr(at + 1, 2);
        return std::all_of(country.begin(), country.end(), [](char c) { return c >= 'A' && c <= 'Z'; }) ? country : std::string();
    }
    return {};
}
