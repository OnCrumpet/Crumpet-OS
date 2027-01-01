// Which numbers reach help. Everything here decides by itself and asks nobody: the tests use it alone.
#pragma once
#include <string>
#include <vector>

/// What the phone knows about where it is.
struct Place {
    std::vector<std::string> network; ///< countries of the network it sees, as in "CA"
    std::vector<std::string> home;    ///< of its SIM card, or else of the language chosen for the phone
    std::vector<std::string> sim;     ///< emergency numbers that the SIM card names
    bool hasSim = false;
    bool onlyEmergency = true;        ///< the modem takes no other calls now
};

/// What somebody typed, without spaces and dashes. Empty if it can't be an emergency number.
std::string plain(const std::string &typed);
/// Whether it is one in any country at all.
bool isSomewhere(const std::string &typed);
/// Whether it counts as an emergency number here, at home or on any phone.
bool isEmergency(const std::string &number, const Place &place);
/// Those worth showing, the best known of this country first. Never empty.
std::vector<std::string> numbersFor(const Place &place);
/// What to dial, to get through: ModemManager refuses some local numbers while there is no network, and every
/// network takes 112.
std::string dialled(const std::string &number, const Place &place);

/// The countries in which networks have this code, such as 302. From the list that NetworkManager uses.
std::vector<std::string> countriesOf(const std::string &code, const std::string &list);
/// "CA" from LANG=fr_CA.UTF-8 in a file like /etc/locale.conf.
std::string countryOfLanguage(const std::string &file);
