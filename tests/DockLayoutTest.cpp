#include "core/DockLayout.h"

#include <gtest/gtest.h>

#include <string>

using namespace kevc;

namespace {

// '1' for a named tab, '0' for one showing only its icon.
std::string names(const std::vector<dock::TabWidth>& tabs, int selected, int available) {
    std::string out;
    for (bool named : dock::namedTabs(tabs, selected, available)) out += named ? '1' : '0';
    return out;
}

} // namespace

TEST(DockLayout, BottomDockIsThirtyPercentAndAtLeast200) {
    EXPECT_EQ(dock::bottomHeight(1000, 0), 300);
    EXPECT_EQ(dock::bottomHeight(640, 0), 200); // the default window: 30% would be 192
    EXPECT_EQ(dock::bottomHeight(900, 0), 270);
}

TEST(DockLayout, BottomDockKeepsTheUsersHeight) {
    EXPECT_EQ(dock::bottomHeight(1000, 420), 420);
    EXPECT_EQ(dock::bottomHeight(640, 90), 90); // smaller than the default is theirs to choose
}

TEST(DockLayout, BottomDockLeavesTheEditorRoom) {
    EXPECT_EQ(dock::bottomHeight(600, 550), 480); // a height chosen in a taller window
    EXPECT_EQ(dock::bottomHeight(250, 0), 130);
    EXPECT_EQ(dock::bottomHeight(100, 0), 0); // no room for both: the editor has it
}

TEST(DockLayout, EveryTabIsNamedWhenTheyFit) {
    const std::vector<dock::TabWidth> tabs(5, {40, 60});
    EXPECT_EQ(names(tabs, 0, 500), "11111");
    EXPECT_EQ(names(tabs, 3, 500), "11111");
}

TEST(DockLayout, NamesGoFromTheRightWhenTheyDont) {
    const std::vector<dock::TabWidth> tabs(5, {40, 60}); // 200 for the icons, 60 a name
    EXPECT_EQ(names(tabs, 0, 499), "11110");
    EXPECT_EQ(names(tabs, 0, 380), "11100");
    EXPECT_EQ(names(tabs, 0, 260), "10000");
    EXPECT_EQ(names(tabs, 0, 259), "00000");
}

TEST(DockLayout, TheSelectedTabKeepsItsNameFirst) {
    const std::vector<dock::TabWidth> tabs(5, {40, 60});
    EXPECT_EQ(names(tabs, 4, 499), "11101");
    EXPECT_EQ(names(tabs, 4, 320), "10001");
    EXPECT_EQ(names(tabs, 2, 260), "00100");
}

TEST(DockLayout, NamesNeverSkipATabToReachAShorterOne) {
    // "Run" would fit where "Compile Log" doesn't, but a named tab after a bare one reads as a gap.
    const std::vector<dock::TabWidth> tabs{{40, 60}, {40, 90}, {40, 30}};
    EXPECT_EQ(names(tabs, 0, 215), "100");
}

TEST(DockLayout, NoTabsAndNoSelection) {
    EXPECT_TRUE(dock::namedTabs({}, 0, 100).empty());
    EXPECT_EQ(names({{40, 60}, {40, 60}}, -1, 180), "10");
}

TEST(DockLayout, AReopenedPanelGoesBackInOrder) {
    // Panels 0..4 were added in that order; 4 (the Terminal) is the only one open.
    EXPECT_EQ(dock::reopenPosition({4}, 0), 0);
    EXPECT_EQ(dock::reopenPosition({0, 4}, 1), 1);
    EXPECT_EQ(dock::reopenPosition({0, 1, 2}, 4), 3); // the last one goes to the end
    EXPECT_EQ(dock::reopenPosition({}, 2), 0);
    // The user dragged the Terminal to the front: a returning panel still goes before the first
    // later one it finds.
    EXPECT_EQ(dock::reopenPosition({4, 0, 2}, 1), 0);
}
