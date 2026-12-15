#pragma once

#include <nlohmann/json.hpp>

#include <cstddef>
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
    // The command's output shows in the Run tab, where it can be stopped. Off for a program with a
    // window of its own: it runs on its own, outliving Kev-C++, and the Run tab stays free.
    bool inRunTab = true;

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

} // namespace custom
} // namespace kevc
