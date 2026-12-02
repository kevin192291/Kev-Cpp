#include "core/Tabs.h"

#include <gtest/gtest.h>

using namespace kevc;
using tabs::Group;

using Positions = std::vector<int>;

TEST(Tabs, EachChoiceClosesItsSide) {
    // Five tabs, the menu opened on the middle one.
    EXPECT_EQ(tabs::toClose(Group::This, 5, 2), Positions({2}));
    EXPECT_EQ(tabs::toClose(Group::Others, 5, 2), Positions({0, 1, 3, 4}));
    EXPECT_EQ(tabs::toClose(Group::Right, 5, 2), Positions({3, 4}));
    EXPECT_EQ(tabs::toClose(Group::Left, 5, 2), Positions({0, 1}));
    EXPECT_EQ(tabs::toClose(Group::All, 5, 2), Positions({0, 1, 2, 3, 4}));
}

TEST(Tabs, NothingToCloseAtTheEnds) {
    EXPECT_TRUE(tabs::toClose(Group::Left, 3, 0).empty());
    EXPECT_TRUE(tabs::toClose(Group::Right, 3, 2).empty());
    EXPECT_EQ(tabs::toClose(Group::Right, 3, 0), Positions({1, 2}));
    EXPECT_EQ(tabs::toClose(Group::Left, 3, 2), Positions({0, 1}));
    // A single tab has no others.
    EXPECT_TRUE(tabs::toClose(Group::Others, 1, 0).empty());
    EXPECT_EQ(tabs::toClose(Group::All, 1, 0), Positions({0}));
}

TEST(Tabs, NotATab) {
    for (Group g : {Group::This, Group::Others, Group::Right, Group::Left, Group::All}) {
        EXPECT_TRUE(tabs::toClose(g, 0, 0).empty());
        EXPECT_TRUE(tabs::toClose(g, 3, -1).empty());
        EXPECT_TRUE(tabs::toClose(g, 3, 3).empty());
    }
}

TEST(Tabs, SaveQuestionNamesASingleFile) {
    EXPECT_EQ(tabs::saveQuestion({"main.cpp"}), "Save changes to main.cpp?");
    EXPECT_EQ(tabs::saveQuestion({"main.cpp", "util.h", "Makefile"}), "Save changes to 3 files?");
}
