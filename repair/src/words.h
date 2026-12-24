#pragma once
#include <map>
#include <string>
#include <vector>

// The texts in the person's language. Words are looked up by their English text, as in the first
// setup, so a missing one is shown in English.
class Words {
public:
    explicit Words(std::string folder) : m_folder(std::move(folder)) {}
    bool speak(const std::string &language); // de, or de_CH.UTF-8
    const std::string &language() const { return m_language; }
    bool rightToLeft() const { return m_language == "ar"; }
    std::vector<std::pair<std::string, std::string>> languages() const; // de, Deutsch
    // "English %1<TAB>what goes in %1<TAB>..."
    std::string say(const std::string &line) const;

private:
    std::string m_folder, m_language = "en";
    std::map<std::string, std::string> m_said;
};

std::vector<std::string> split(const std::string &line, char at);
