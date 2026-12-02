#pragma once

#include <vector>

// The docks' arithmetic: how tall the bottom dock is, which of its tabs keep their names when they
// don't all fit, and where a panel's tab goes when the panel comes back.
namespace kevc::dock {

// The bottom dock's height in a column `column` pixels high (the editor above it, and the dock):
// the height the user dragged it to (`chosen`, 0 if they never did), else 30% of the column and at
// least 200 px. Never so tall that the editor keeps less than 120 px, where the column allows.
int bottomHeight(int column, int chosen);

struct TabWidth {
    int bare; // the tab with only its icon (and, on the selected tab, its menu button)
    int name; // what showing its name adds
};

// Which tabs of a row `available` pixels wide show their names. All of them when they fit. When
// they don't, the selected tab keeps its name and the rest lose theirs from the right, so the row
// reads names first, then icons, and never needs scroll arrows until even the icons don't fit.
std::vector<bool> namedTabs(const std::vector<TabWidth>& tabs, int selected, int available);

// Where a panel's tab goes when the panel is reopened: before the first tab of a panel that was
// registered after it, so the tabs keep the order the panels were added in (Problems before Output
// before Run) however often they close and come back. `open` holds, tab by tab, each open panel's
// place in that order; `panel` is the returning one's. The result is a tab position, `open.size()`
// for the end.
int reopenPosition(const std::vector<int>& open, int panel);

} // namespace kevc::dock
