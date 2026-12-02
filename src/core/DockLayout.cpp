#include "core/DockLayout.h"

#include <algorithm>

namespace kevc::dock {

namespace {

constexpr int kMinHeight = 200; // room for a few lines of build output or a terminal prompt with history
constexpr int kMinEditor = 120;

} // namespace

int bottomHeight(int column, int chosen) {
    const int wanted = chosen > 0 ? chosen : std::max(kMinHeight, column * 30 / 100);
    return std::max(0, std::min(wanted, column - kMinEditor));
}

std::vector<bool> namedTabs(const std::vector<TabWidth>& tabs, int selected, int available) {
    const int count = static_cast<int>(tabs.size());
    std::vector<bool> named(tabs.size(), false);
    int used = 0;
    for (const TabWidth& tab : tabs) used += tab.bare;
    if (selected >= 0 && selected < count && used + tabs[selected].name <= available) {
        named[selected] = true;
        used += tabs[selected].name;
    }
    for (int i = 0; i < count; ++i) {
        if (i == selected) continue;
        if (used + tabs[i].name > available) break; // names stop here: the rest of the row is icons
        named[i] = true;
        used += tabs[i].name;
    }
    return named;
}

int reopenPosition(const std::vector<int>& open, int panel) {
    const auto later = std::find_if(open.begin(), open.end(), [panel](int other) { return other > panel; });
    return static_cast<int>(later - open.begin());
}

} // namespace kevc::dock
