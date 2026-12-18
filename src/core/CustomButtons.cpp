#include "core/CustomButtons.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <sstream>

namespace kevc::custom {

using json = nlohmann::json;

namespace {

std::string trimmed(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

bool endsWith(const std::string& s, const std::string& end) {
    return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// What a command's words name as the thing it runs: a path, or a script by its extension.
bool namesAFile(const std::string& word) {
    static const std::array kScripts{".py", ".sh", ".bash", ".js", ".mjs", ".cjs",
                                     ".ts", ".rb", ".pl",   ".lua", ".php", ".jar"};
    if (word.find('/') != std::string::npos) return true;
    return std::any_of(kScripts.begin(), kScripts.end(), [&](const char* ext) { return endsWith(word, ext); });
}

} // namespace

json toJson(const std::vector<CustomButton>& buttons) {
    json out = json::array();
    for (const auto& b : buttons)
        out.push_back(
            {{"text", b.text}, {"command", b.command}, {"onToolbar", b.onToolbar}, {"showOutput", b.showOutput}});
    return out;
}

std::vector<CustomButton> fromJson(const json& j) {
    std::vector<CustomButton> out;
    if (!j.is_array()) return out;
    for (const auto& entry : j) {
        if (out.size() == kMaxButtons) break;
        if (!entry.is_object()) continue;
        CustomButton b;
        const auto text = entry.find("text"), command = entry.find("command");
        if (command == entry.end() || !command->is_string() || trimmed(command->get<std::string>()).empty()) continue;
        b.command = command->get<std::string>();
        b.text = text != entry.end() && text->is_string() ? text->get<std::string>() : std::string();
        if (trimmed(b.text).empty()) b.text = defaultText(b.command);
        const auto flag = [&](const char* key, bool fallback) {
            const auto it = entry.find(key);
            return it != entry.end() && it->is_boolean() ? it->get<bool>() : fallback;
        };
        b.onToolbar = flag("onToolbar", true);
        // "inRunTab" is what Kev-C++ called it when output went to the Run tab.
        b.showOutput = flag("showOutput", flag("inRunTab", true));
        out.push_back(std::move(b));
    }
    return out;
}

std::string defaultText(const std::string& command) {
    std::vector<std::string> words;
    std::istringstream in(command);
    for (std::string w; in >> w;) {
        // Quotes around a word ("./my tools/x.py" would be split anyway; the name is what matters).
        std::erase_if(w, [](char c) { return c == '"' || c == '\''; });
        if (!w.empty()) words.push_back(w);
    }
    // Leading VAR=value assignments set the environment; they aren't what runs.
    auto first = std::find_if(words.begin(), words.end(), [](const std::string& w) {
        const auto eq = w.find('=');
        return eq == std::string::npos || eq == 0 || w.find('/') < eq;
    });
    if (first == words.end()) return trimmed(command);
    auto named = std::find_if(first, words.end(), [](const std::string& w) { return w[0] != '-' && namesAFile(w); });
    const std::string& word = named != words.end() ? *named : *first;
    std::string name = std::filesystem::path(word).filename().string();
    if (named != words.end()) name = std::filesystem::path(name).stem().string();
    return name.empty() ? word : name;
}

Rows fromRows(const std::vector<CustomButton>& rows) {
    Rows out;
    for (const auto& row : rows) {
        if (out.buttons.size() == kMaxButtons) break;
        CustomButton b = row;
        b.text = trimmed(b.text);
        b.command = trimmed(b.command);
        if (b.text.empty() && b.command.empty()) continue;
        if (b.command.empty()) {
            out.error = "“" + b.text + "” has no command: give it one, or clear its text.";
            return out;
        }
        if (b.text.empty()) b.text = defaultText(b.command);
        out.buttons.push_back(std::move(b));
    }
    return out;
}

std::vector<std::string> shellCommand(const std::string& command) {
    return {"/bin/sh", "-c", command};
}

std::string tooltip(const CustomButton& button, bool running) {
    if (running) return "Stop " + button.text;
    const std::string where = button.showOutput ? "Its output shows in a tab named " + button.text + "."
                                                : "It runs on its own and keeps running after Kev-C++ closes.";
    return button.command + "\nRuns in the project folder. " + where +
           "\nRight-click to change this project's buttons.";
}

int runningTab(const std::vector<OutputTab>& tabs, const std::string& command, const std::filesystem::path& root) {
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].running && tabs[i].command == command && tabs[i].root == root) return int(i);
    return -1;
}

Click click(const std::vector<OutputTab>& tabs, const std::string& command, const std::filesystem::path& root) {
    if (const int running = runningTab(tabs, command, root); running >= 0) return {true, running};
    auto first = [&](auto&& fits) {
        for (size_t i = 0; i < tabs.size(); ++i)
            if (!tabs[i].running && fits(tabs[i])) return int(i);
        return -1;
    };
    if (const int last = first([&](const OutputTab& t) { return t.command == command && t.root == root; }); last >= 0)
        return {false, last};
    if (const int other = first([&](const OutputTab& t) { return t.root != root; }); other >= 0) return {false, other};
    if (tabs.size() < kMaxButtons) return {false, -1};
    return {false, first([](const OutputTab&) { return true; })};
}

} // namespace kevc::custom
