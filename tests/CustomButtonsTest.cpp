#include "core/CustomButtons.h"

#include <gtest/gtest.h>

using namespace kevc;

TEST(CustomButtons, TextIsWhatTheCommandRuns) {
    EXPECT_EQ(custom::defaultText("python3 ./tools/flash.py --port 2"), "flash");
    EXPECT_EQ(custom::defaultText("~/kevin/deploy.sh"), "deploy");
    EXPECT_EQ(custom::defaultText("  /usr/bin/meld . ../other"), "meld");
    EXPECT_EQ(custom::defaultText("make flash"), "make");
    EXPECT_EQ(custom::defaultText("python3 -m http.server"), "python3");
    EXPECT_EQ(custom::defaultText("python3 -u tools/gen.py"), "gen");
    EXPECT_EQ(custom::defaultText("PORT=/dev/ttyUSB0 DEBUG=1 node ./scripts/upload.mjs"), "upload");
    EXPECT_EQ(custom::defaultText("\"./my tool.sh\""), "my"); // quoted names lose their quotes
    EXPECT_EQ(custom::defaultText("bash run-all.sh"), "run-all");
}

TEST(CustomButtons, RowsBecomeButtons) {
    const auto rows = custom::fromRows({{"  Flash ", " python3 ./tools/flash.py ", true, true},
                                        {"", "", true, true},
                                        {"", "~/bin/scope.sh", false, false},
                                        {" ", " ", false, true}});
    EXPECT_EQ(rows.error, "");
    ASSERT_EQ(rows.buttons.size(), 2u);
    EXPECT_EQ(rows.buttons[0], (CustomButton{"Flash", "python3 ./tools/flash.py", true, true}));
    EXPECT_EQ(rows.buttons[1], (CustomButton{"scope", "~/bin/scope.sh", false, false}));

    const auto missing = custom::fromRows({{"Flash", "make flash"}, {"Deploy", "  "}});
    EXPECT_EQ(missing.error, "“Deploy” has no command: give it one, or clear its text.");
}

TEST(CustomButtons, SavedAsJsonAtMostFive) {
    std::vector<CustomButton> buttons;
    for (int i = 1; i <= 7; ++i)
        buttons.push_back({"B" + std::to_string(i), "echo " + std::to_string(i), i % 2 == 0, i < 3});
    const auto j = custom::toJson(buttons);
    EXPECT_EQ(j[0],
              (nlohmann::json{{"text", "B1"}, {"command", "echo 1"}, {"onToolbar", false}, {"showOutput", true}}));
    const auto back = custom::fromJson(j);
    ASSERT_EQ(back.size(), custom::kMaxButtons);
    EXPECT_EQ(back, std::vector<CustomButton>(buttons.begin(), buttons.begin() + 5));

    // Hand-edited files: entries without a command are skipped, missing fields get their defaults.
    const char* edited = R"([{"text": "No command"}, "junk", {"command": "./run.sh"},
                             {"text": "Gen", "command": "make gen", "onToolbar": "yes"}])";
    const auto loose = custom::fromJson(nlohmann::json::parse(edited));
    ASSERT_EQ(loose.size(), 2u);
    EXPECT_EQ(loose[0], (CustomButton{"run", "./run.sh", true, true}));
    EXPECT_EQ(loose[1], (CustomButton{"Gen", "make gen", true, true}));
    EXPECT_TRUE(custom::fromJson(nlohmann::json::object()).empty());

    // Saved before output had tabs of its own, when it went to the Run tab.
    const auto old = custom::fromJson(nlohmann::json::parse(R"([{"command": "./tiled", "inRunTab": false},
                                                                {"command": "make", "inRunTab": true}])"));
    ASSERT_EQ(old.size(), 2u);
    EXPECT_FALSE(old[0].showOutput);
    EXPECT_TRUE(old[1].showOutput);
}

TEST(CustomButtons, CommandsRunThroughShInTheProjectFolder) {
    EXPECT_EQ(custom::shellCommand("python3 ./tools/x.py"),
              (std::vector<std::string>{"/bin/sh", "-c", "python3 ./tools/x.py"}));
    const CustomButton b{"Flash", "make flash", true, true};
    EXPECT_EQ(custom::tooltip(b, true), "Stop Flash");
    EXPECT_NE(custom::tooltip(b, false).find("make flash\n"), std::string::npos);
    EXPECT_NE(custom::tooltip(b, false).find("a tab named Flash"), std::string::npos);
    EXPECT_NE(custom::tooltip({"App", "./app", true, false}, false).find("on its own"), std::string::npos);
}

// The Run tab stays the program's: each button's output has a tab of its own, so a tool such as a
// tilemap editor stays open while the program is run and debugged.
TEST(CustomButtons, EachButtonsOutputHasATabOfItsOwn) {
    const std::filesystem::path game = "/home/k/game", other = "/home/k/other";
    using Tabs = std::vector<custom::OutputTab>;
    // The first click makes a tab; a second one while it runs stops it.
    EXPECT_EQ(custom::click({}, "./tiled", game), (custom::Click{false, -1}));
    Tabs tabs{{"./tiled", game, true}};
    EXPECT_EQ(custom::runningTab(tabs, "./tiled", game), 0);
    EXPECT_EQ(custom::click(tabs, "./tiled", game), (custom::Click{true, 0}));
    // Another button doesn't touch it: it gets a tab too.
    EXPECT_EQ(custom::click(tabs, "make flash", game), (custom::Click{false, -1}));
    // Once ended, a button runs again in the tab it had, not in another button's ended tab, which
    // keeps its output.
    tabs = {{"make flash", game, false}, {"./tiled", game, false}};
    EXPECT_EQ(custom::click(tabs, "./tiled", game), (custom::Click{false, 1}));
    EXPECT_EQ(custom::click(tabs, "./seed.sh", game), (custom::Click{false, -1}));
    // The same command in another project is another button; a closed project's tabs are reused.
    EXPECT_EQ(custom::runningTab({{"./tiled", other, true}}, "./tiled", game), -1);
    EXPECT_EQ(custom::click({{"./tiled", other, false}, {"make", game, false}}, "./tiled", game),
              (custom::Click{false, 0}));
    // At five tabs, the first ended one is reused; with all five running, a sixth is made.
    tabs = {{"a", game, true}, {"b", game, false}, {"c", game, true}, {"d", game, false}, {"e", game, true}};
    EXPECT_EQ(custom::click(tabs, "f", game), (custom::Click{false, 1}));
    tabs[1].running = tabs[3].running = true;
    EXPECT_EQ(custom::click(tabs, "f", game), (custom::Click{false, -1}));
    EXPECT_EQ(custom::click(tabs, "c", game), (custom::Click{true, 2}));
}
