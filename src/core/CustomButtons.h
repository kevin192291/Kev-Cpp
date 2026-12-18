#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace kevc {

// A button of the project's own (Tools → Custom Buttons): its text on the toolbar runs a command
// line in the project folder, `python3 ./tools/flash.py` or `~/bin/deploy.sh`. Kept in the project's
// .kevc, so the buttons go wherever the project goes.
struct CustomButton {
    std::string text;
    std::string command;
    bool onToolbar = true; // else only in the Tools menu
    // The command's output shows in a tab of its own, named after the button, where it runs until it
    // ends or the button is clicked again; the Run tab stays free for the project's program, so a tool
    // (a tilemap editor) can stay open while the program is run and debugged. Off: it runs on its own,
    // with no output shown, and outlives Kev-C++.
    bool showOutput = true;

    bool operator==(const CustomButton&) const = default;
};

namespace custom {

constexpr size_t kMaxButtons = 5;

nlohmann::json toJson(const std::vector<CustomButton>& buttons);
// Entries without a command are skipped, and anything after the first kMaxButtons.
std::vector<CustomButton> fromJson(const nlohmann::json& j);

// The text a button gets when only its command is given: the name of the script or program it runs
// ("python3 ./tools/flash.py --port 2" → "flash", "~/bin/deploy.sh" → "deploy", "make flash" → "make").
std::string defaultText(const std::string& command);

// The dialog's rows as buttons: text and command trimmed, empty rows left out, a missing text made
// from the command. `error` says what's wrong instead when a row has text but no command.
struct Rows {
    std::vector<CustomButton> buttons;
    std::string error;
};
Rows fromRows(const std::vector<CustomButton>& rows);

// How a command runs: /bin/sh, in the project folder, so `./` and `~` mean what they do in a terminal
// on any computer the project goes to.
std::vector<std::string> shellCommand(const std::string& command);

// The button's tooltip: what it runs and where its output goes, or how to stop it while it runs.
std::string tooltip(const CustomButton& button, bool running);

// A tab showing a button's output: the command it runs or last ran, the project it's from, and
// whether that still runs.
struct OutputTab {
    std::string command;
    std::filesystem::path root;
    bool running = false;
};

// The tab running `command` from the project at `root`, or -1.
int runningTab(const std::vector<OutputTab>& tabs, const std::string& command, const std::filesystem::path& root);

// What a click on a button that shows its output does. A running command is stopped; otherwise it
// runs in the tab it ran in last, keeping its place in the docks, else in a tab of another project's
// (closed: its output is of no use), else in a new tab (`tab` -1) while there are fewer than
// kMaxButtons, else in the first tab whose command has ended. Never in a tab that's running something.
struct Click {
    bool stop = false;
    int tab = -1;
    bool operator==(const Click&) const = default;
};
Click click(const std::vector<OutputTab>& tabs, const std::string& command, const std::filesystem::path& root);

} // namespace custom
} // namespace kevc
