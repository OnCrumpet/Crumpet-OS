#include "words.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

std::vector<std::string> split(const std::string &line, char at)
{
    std::vector<std::string> parts;
    std::stringstream rest(line);
    for (std::string part; std::getline(rest, part, at);)
        parts.push_back(part);
    return parts;
}

// Only what the files in words/ are: one object with texts in it. Letters are written as they are,
// so \u is not known here; tests/pages.py makes sure that there is none.
static std::map<std::string, std::string> read(const std::string &path)
{
    std::ifstream file(path);
    std::map<std::string, std::string> all;
    std::string text, key;
    bool inside = false, haveKey = false;
    for (char c; file.get(c);) {
        if (!inside) {
            inside = c == '"';
        } else if (c == '\\') {
            file.get(c);
            text += c;
        } else if (c != '"') {
            text += c;
        } else {
            inside = false;
            if (haveKey)
                all[key] = text;
            else
                key = text;
            haveKey = !haveKey;
            text.clear();
        }
    }
    return all;
}

bool Words::speak(const std::string &language)
{
    const std::string two = language.substr(0, 2);
    if (two == "en") {
        m_said.clear();
    } else {
        if (two.size() < 2 || !std::all_of(two.begin(), two.end(), [](char c) { return c >= 'a' && c <= 'z'; }))
            return false;
        auto said = read(m_folder + "/" + two + ".json");
        if (said.empty())
            return false;
        m_said = std::move(said);
    }
    m_language = two;
    return true;
}

std::vector<std::pair<std::string, std::string>> Words::languages() const
{
    std::vector<std::pair<std::string, std::string>> all{{"en", "English"}};
    std::error_code none;
    for (const auto &file : std::filesystem::directory_iterator(m_folder, none))
        if (file.path().extension() == ".json")
            all.emplace_back(file.path().stem(), read(file.path())["English"]);
    std::sort(all.begin() + 1, all.end());
    return all;
}

std::string Words::say(const std::string &line) const
{
    const auto parts = split(line, '\t');
    if (parts.empty())
        return {};
    const auto found = m_said.find(parts[0]);
    std::string text = found == m_said.end() ? parts[0] : found->second;
    for (size_t i = 1; i < parts.size(); ++i)
        if (const auto at = text.find("%" + std::to_string(i)); at != std::string::npos)
            text.replace(at, 2, parts[i]);
    return text;
}
