#pragma once

#include <string>
#include <vector>

namespace kevc::tabs {

// The editor tabs' right-click menu: which tabs a Close choice made on one tab closes.
enum class Group {
    This,   // Close
    Others, // Close Others
    Right,  // Close All to the Right
    Left,   // Close All to the Left
    All,    // Close All
};

// The positions, left to right, of the tabs that `group` closes when chosen on the tab at `index`
// out of `count`. Empty when there are none (the menu item is greyed out then), or `index` isn't a tab.
std::vector<int> toClose(Group group, int count, int index);

// Asked before closing tabs whose files have unsaved changes: the file's name when there's one
// ("Save changes to main.cpp?"), else how many.
std::string saveQuestion(const std::vector<std::string>& unsavedNames);

} // namespace kevc::tabs
