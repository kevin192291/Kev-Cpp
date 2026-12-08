#include "core/GitStatus.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>
#include <unistd.h>

using namespace kevc::git;
namespace fs = std::filesystem;
using namespace std::string_literals;

TEST(GitStatus, ReadsPorcelainOutput) {
    const std::string out = "# branch.oid 637ca649ba1c1838f574879ee190aa9e0b745e33\0"s
                            "# branch.head master\0"s
                            "# branch.upstream origin/master\0"s
                            "# branch.ab +3 -1\0"s
                            "1 .M N... 100644 100644 100644 aaa bbb src/main.cpp\0"s
                            "1 M. N... 100644 100644 100644 aaa bbb src/staged.cpp\0"s
                            "1 MM N... 100644 100644 100644 aaa bbb both.cpp\0"s
                            "1 A. N... 000000 100644 100644 000 bbb src/new/added.h\0"s
                            "? notes/todo list.txt\0"s
                            "1 .D N... 100644 100644 000000 aaa aaa gone.c\0"s
                            "2 R. N... 100644 100644 100644 aaa aaa R100 src/renamed.cpp\0src/old name.cpp\0"s
                            "u UU N... 100644 100644 100644 100644 a b c merge.cpp\0"s
                            "u AA N... 000000 100644 100644 100644 a b c both-added.cpp\0"s;
    const Status s = parseStatus(out);
    const Changes& c = s.changes;
    EXPECT_EQ(c.at("src/main.cpp"), FileState::Modified);
    EXPECT_EQ(c.at("src/staged.cpp"), FileState::Modified); // staged, still not committed
    EXPECT_EQ(c.at("both.cpp"), FileState::Modified);
    EXPECT_EQ(c.at("src/new/added.h"), FileState::Added);
    EXPECT_EQ(c.at("notes/todo list.txt"), FileState::Untracked);
    EXPECT_EQ(c.at("gone.c"), FileState::Deleted);
    EXPECT_EQ(c.at("src/renamed.cpp"), FileState::Modified);
    EXPECT_FALSE(c.count("src/old name.cpp")); // the rename's old name
    EXPECT_EQ(c.at("merge.cpp"), FileState::Conflicted);
    EXPECT_EQ(c.at("both-added.cpp"), FileState::Conflicted);
    EXPECT_EQ(c.size(), 9u);
    EXPECT_TRUE(s.branch.hasCommits);
    EXPECT_TRUE(s.branch.hasUpstream);
    EXPECT_EQ(s.branch.ahead, 3);

    const Status empty = parseStatus("# branch.oid (initial)\0# branch.head master\0? a.c\0"s);
    EXPECT_FALSE(empty.branch.hasCommits);
    EXPECT_FALSE(empty.branch.hasUpstream);
    EXPECT_EQ(empty.changes.at("a.c"), FileState::Untracked);
    EXPECT_TRUE(parseStatus("").changes.empty());
}

TEST(GitStatus, AsksWhatIsntPushedOnlyWhenItMustBeAsked) {
    EXPECT_EQ(unpushedQuery({.hasCommits = false}), UnpushedQuery::None);
    EXPECT_EQ(unpushedQuery({.hasCommits = true, .hasUpstream = true, .ahead = 0}), UnpushedQuery::None);
    EXPECT_EQ(unpushedQuery({.hasCommits = true, .hasUpstream = true, .ahead = 2}), UnpushedQuery::Log);
    EXPECT_EQ(unpushedQuery({.hasCommits = true, .hasUpstream = false}), UnpushedQuery::RemotesFirst);

    EXPECT_EQ(parseNames("a.c\0src/b c.h\0\0\nlater.txt\0"s), (std::vector<std::string>{"a.c", "src/b c.h", "later.txt"}));
    EXPECT_TRUE(parseNames("").empty());
}

TEST(GitStatus, MarksFilesAndTheFoldersThatHoldThem) {
    Status s;
    s.branch = {.hasCommits = true, .hasUpstream = true, .ahead = 1};
    s.changes = {{"src/edit.cpp", FileState::Modified},
                 {"src/new/fresh.h", FileState::Untracked},
                 {"docs/staged.md", FileState::Added},
                 {"old/gone.c", FileState::Deleted},
                 {"merge.cpp", FileState::Conflicted}};
    const std::vector<std::string> tracked = {"README.md", "src/edit.cpp", "src/ok.cpp",  "src/lib/deep/x.cpp",
                                              "old/kept.c", "docs/guide.md", "merge.cpp", "old/gone.c"};
    const Unpushed unpushed{.files = {"src/lib/deep/x.cpp", "src/edit.cpp"}};
    const Marks m = marks(s, tracked, unpushed, "");
    EXPECT_EQ(m.at("README.md"), Mark::Pushed);
    EXPECT_EQ(m.at("src/ok.cpp"), Mark::Pushed);
    EXPECT_EQ(m.at("src/lib/deep/x.cpp"), Mark::Unpushed);
    EXPECT_EQ(m.at("src/edit.cpp"), Mark::Edited); // changes in the work tree count over unpushed commits
    EXPECT_EQ(m.at("src/new/fresh.h"), Mark::New);
    EXPECT_EQ(m.at("docs/staged.md"), Mark::New);
    EXPECT_EQ(m.at("merge.cpp"), Mark::Conflict);
    EXPECT_FALSE(m.count("old/gone.c")); // not in the tree, but…
    EXPECT_EQ(m.at("old"), Mark::Edited); // …its folder changed
    // A folder shows the most pressing mark inside it.
    EXPECT_EQ(m.at("src"), Mark::Edited);
    EXPECT_EQ(m.at("src/new"), Mark::New);
    EXPECT_EQ(m.at("src/lib"), Mark::Unpushed);
    EXPECT_EQ(m.at("src/lib/deep"), Mark::Unpushed);
    EXPECT_EQ(m.at("docs"), Mark::New);
    EXPECT_FALSE(m.count("build")); // ignored: nothing at all

    // The open folder is a subfolder of the work tree: keys start inside it, the rest is left out.
    const Marks sub = marks(s, tracked, unpushed, "src");
    EXPECT_EQ(sub.at("edit.cpp"), Mark::Edited);
    EXPECT_EQ(sub.at("lib"), Mark::Unpushed);
    EXPECT_EQ(sub.at("new/fresh.h"), Mark::New);
    EXPECT_FALSE(sub.count("README.md"));
    EXPECT_FALSE(sub.count(""));
    EXPECT_EQ(marks(s, tracked, unpushed, "src/").size(), sub.size());

    // Nothing pushed anywhere (no remotes): committed files show the up arrow.
    const Marks local = marks(s, tracked, Unpushed{.everything = true}, "");
    EXPECT_EQ(local.at("README.md"), Mark::Unpushed);
    EXPECT_EQ(local.at("docs"), Mark::New);

    EXPECT_STREQ(markIcon(Mark::Pushed), "kevc-git-pushed");
    EXPECT_EQ(markIcon(Mark::None), nullptr);
    EXPECT_STREQ(markTooltip(Mark::Edited, false), "Changed since the last commit");
    EXPECT_STREQ(markTooltip(Mark::Edited, true), "Holds changes that aren't committed yet");
}

namespace {

std::string run(const std::string& cmd) {
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return {};
    std::string out;
    char buffer[4096];
    for (size_t n; (n = fread(buffer, 1, sizeof buffer, pipe)) > 0;) out.append(buffer, n);
    pclose(pipe);
    return out;
}

std::string shell(const std::vector<std::string>& argv) {
    std::string cmd;
    for (const auto& a : argv) cmd += " '" + a + "'";
    return cmd;
}

// The marks for `dir`, asked of git the way MainWindow asks.
Marks marksOf(const fs::path& dir) {
    const std::string cd = "cd '" + dir.string() + "' &&";
    const Status status = parseStatus(run(cd + shell(statusCommand())));
    const auto tracked = parseNames(run(cd + shell(trackedCommand())));
    Unpushed unpushed;
    switch (unpushedQuery(status.branch)) {
    case UnpushedQuery::None: unpushed.everything = !status.branch.hasCommits; break;
    case UnpushedQuery::RemotesFirst:
        if (run(cd + shell(remotesCommand())).empty()) {
            unpushed.everything = true;
            break;
        }
        [[fallthrough]];
    case UnpushedQuery::Log:
        for (auto& f : parseNames(run(cd + shell(unpushedCommand())))) unpushed.files.insert(f);
        break;
    }
    return marks(status, tracked, unpushed, "");
}

} // namespace

// The real git agrees: a clone of a bare "remote", pushed, then committed to, edited and added to.
TEST(GitStatus, MatchesARealRepository) {
    const fs::path base = fs::temp_directory_path() / ("kevc-git-" + std::to_string(::getpid()));
    fs::remove_all(base);
    const fs::path dir = base / "work", remote = base / "remote.git";
    fs::create_directories(dir / "src");
    auto write = [&](const char* name, const char* text) { std::ofstream(dir / name) << text; };
    const std::string git = "git -C '" + dir.string() + "' -c user.name=t -c user.email=t@t ";
    auto sh = [](const std::string& cmd) { return std::system((cmd + " >/dev/null 2>&1").c_str()); };

    ASSERT_EQ(sh("git init -q -b main '" + dir.string() + "'"), 0);
    write("src/main.cpp", "int main() {}\n");
    write("src/util.cpp", "\n");
    write("README.md", "hi\n");
    write(".gitignore", "build/\n");
    fs::create_directories(dir / "build");
    write("build/out.o", "x");
    ASSERT_EQ(sh(git + "add . && " + git + "commit -qm one"), 0);
    // No remote at all: nothing is pushed.
    Marks m = marksOf(dir);
    EXPECT_EQ(m.at("README.md"), Mark::Unpushed);
    EXPECT_FALSE(m.count("build"));
    EXPECT_FALSE(m.count("build/out.o"));

    ASSERT_EQ(sh("git init -q --bare '" + remote.string() + "'"), 0);
    ASSERT_EQ(sh(git + "remote add origin '" + remote.string() + "' && " + git + "push -q -u origin main"), 0);
    m = marksOf(dir);
    EXPECT_EQ(m.at("README.md"), Mark::Pushed);
    EXPECT_EQ(m.at("src"), Mark::Pushed);

    write("src/util.cpp", "int util();\n");
    ASSERT_EQ(sh(git + "commit -qam two"), 0); // committed, not pushed
    write("src/main.cpp", "int main() { return 0; }\n");
    write("src/extra file.cpp", "\n");
    m = marksOf(dir);
    EXPECT_EQ(m.at("README.md"), Mark::Pushed);
    EXPECT_EQ(m.at("src/util.cpp"), Mark::Unpushed);
    EXPECT_EQ(m.at("src/main.cpp"), Mark::Edited);
    EXPECT_EQ(m.at("src/extra file.cpp"), Mark::New); // spaces, unquoted thanks to -z
    EXPECT_EQ(m.at("src"), Mark::Edited);

    // A new branch that isn't pushed: only what its own commits changed is unpushed.
    ASSERT_EQ(sh(git + "checkout -q -b topic && " + git + "add . && " + git + "commit -qm three"), 0);
    m = marksOf(dir);
    EXPECT_EQ(m.at("README.md"), Mark::Pushed);
    EXPECT_EQ(m.at("src/main.cpp"), Mark::Unpushed);
    EXPECT_EQ(m.at("src/util.cpp"), Mark::Unpushed);
    EXPECT_EQ(m.at("src/extra file.cpp"), Mark::Unpushed);

    fs::remove_all(base);
    EXPECT_EQ(statusCommand().front(), "git");
}
