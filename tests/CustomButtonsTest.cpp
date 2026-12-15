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
    EXPECT_EQ(j[0], (nlohmann::json{{"text", "B1"}, {"command", "echo 1"}, {"onToolbar", false}, {"inRunTab", true}}));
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
}

TEST(CustomButtons, CommandsRunThroughShInTheProjectFolder) {
    EXPECT_EQ(custom::shellCommand("python3 ./tools/x.py"),
              (std::vector<std::string>{"/bin/sh", "-c", "python3 ./tools/x.py"}));
    const CustomButton b{"Flash", "make flash", true, true};
    EXPECT_EQ(custom::tooltip(b, true), "Stop Flash (Ctrl+F2)");
    EXPECT_NE(custom::tooltip(b, false).find("make flash\n"), std::string::npos);
    EXPECT_NE(custom::tooltip(b, false).find("Run tab"), std::string::npos);
    EXPECT_NE(custom::tooltip({"App", "./app", true, false}, false).find("on its own"), std::string::npos);
}
