#include "core/ProjectKinds.h"

#include "core/Settings.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace kevc;

namespace {

// Everything that can be open, in the order of each row's letters below.
struct Open {
    const char* name;
    const char* profile;
    bool packageJson;
    WebFlavor flavor;
};
const std::vector<Open> kOpen{
    {"nothing", "none", false, WebFlavor::Plain},
    {"a plain folder", "folder", false, WebFlavor::Plain},
    {"a C++ project", "cpp", false, WebFlavor::Plain},
    {"a C project", "c", false, WebFlavor::Plain},
    {"TypeScript, no package.json", "web", false, WebFlavor::Plain},
    {"TypeScript with a package.json", "web", true, WebFlavor::Plain},
    {"a Vite or Svelte project", "web", true, WebFlavor::Vite},
    {"a SvelteKit project", "web", true, WebFlavor::SvelteKit},
};

ProjectTools toolsOf(const Open& open) {
    WebProject web;
    web.hasPackageJson = open.packageJson;
    web.flavor = open.flavor;
    return projectTools(open.profile, web);
}

// One letter per kOpen entry: '1' where it shows, '0' where it's hidden.
struct Row {
    const char* id;
    const char* shows;
};

} // namespace

// The first two columns (nothing, a plain folder) have nothing to build, run or debug: they show the
// file and edit groups and the Terminal, and the rest arrives with a project.
TEST(ProjectKinds, ToolbarGroupsShowOnlyWhereTheirToolIs) {
    const std::vector<Row> rows{
        {"file", "11111111"},
        {"edit", "11111111"},
        {"build", "00111111"},   // the compiler's buttons, or a web project's own
        {"debug", "00110011"},   // plain TypeScript has no debugger
        {"project", "00110000"}, // Project Options: the compiler's
        {"web", "00000111"},     // npm's buttons and Running Servers; never with C or C++
    };
    for (const Row& row : rows)
        for (size_t i = 0; i < kOpen.size(); ++i)
            EXPECT_EQ(toolbarGroupApplies(row.id, toolsOf(kOpen[i])), row.shows[i] == '1')
                << "the " << row.id << " group with " << kOpen[i].name << " open";
}

TEST(ProjectKinds, PanelsShowOnlyWhereTheirToolIs) {
    const std::vector<Row> rows{
        {"compiler", "00111111"},
        {"compile-log", "00111111"},
        {"run", "00111111"},
        {"debug", "00110011"},
        {"terminal", "11111111"},
        {"dev-server", "00001111"},
        {"tests", "00000111"}, // npm's: they wait for a package.json
        {"deps", "00000111"},
        {"env", "00000001"}, // SvelteKit's
        {"traces", "00000001"},
    };
    for (const Row& row : rows)
        for (size_t i = 0; i < kOpen.size(); ++i)
            EXPECT_EQ(panelApplies(row.id, toolsOf(kOpen[i])), row.shows[i] == '1')
                << "the " << row.id << " panel with " << kOpen[i].name << " open";
}

TEST(ProjectKinds, AWebProjectStartsWithSevenPanels) {
    // The ones a SvelteKit project uses all the time; Environment, Traces and Dependencies are
    // opened from the menus, or the dock would have more tabs than it can name.
    const Settings settings; // in memory: every panel on Auto
    std::string open;
    for (const char* panel :
         {"compiler", "compile-log", "run", "debug", "terminal", "dev-server", "tests", "env", "traces", "deps"})
        if (panelShown(settings, panel, "web")) open += std::string(panel) + " ";
    EXPECT_EQ(open, "compiler compile-log run debug terminal dev-server tests ");
}

TEST(ProjectKinds, EachProjectsTools) {
    auto letters = [](bool ProjectTools::* tool) {
        std::string out;
        for (const Open& open : kOpen) out += toolsOf(open).*tool ? '1' : '0';
        return out;
    };
    EXPECT_EQ(letters(&ProjectTools::compiler), "00110000");
    EXPECT_EQ(letters(&ProjectTools::gdb), "00110000"); // the GDB Console never shows in a web project
    EXPECT_EQ(letters(&ProjectTools::debugger), "00110011");
    EXPECT_EQ(letters(&ProjectTools::webBuild), "00001111");
    EXPECT_EQ(letters(&ProjectTools::devServer), "00001111"); // no server commands outside web projects
    EXPECT_EQ(letters(&ProjectTools::packageJson), "00000111");
    EXPECT_EQ(letters(&ProjectTools::svelteKit), "00000001");
}

TEST(ProjectKinds, TheWelcomeTabListsTheKeysOfWhatsOpen) {
    auto keysOf = [](const Open& open) {
        std::string out;
        for (const KeyHint& hint : welcomeKeys(toolsOf(open))) out += hint.keys + "=" + hint.does + "; ";
        return out;
    };
    const std::string always = "Ctrl+Shift+N=new project; Ctrl+O=open a project or folder; "
                               "Ctrl+P=search files and text; Ctrl+Shift+F=find in all files; "
                               "Ctrl+I=auto format the file or selection; ";
    const std::string debug = "F5=debug (F6 step over, F7 step into, F8 continue); ";
    const std::string compile = "F9 / F10 / F11=compile / run / compile and run; ";
    const std::string web = "F9 / F10=check types / run in the browser; Ctrl+F12=production build; ";
    EXPECT_EQ(keysOf(kOpen[0]), always); // nothing open: no key that would do nothing
    EXPECT_EQ(keysOf(kOpen[1]), always);
    EXPECT_EQ(keysOf(kOpen[2]), always + compile + debug);
    EXPECT_EQ(keysOf(kOpen[3]), always + compile + debug);
    EXPECT_EQ(keysOf(kOpen[4]), always + web); // plain TypeScript has no debugger
    EXPECT_EQ(keysOf(kOpen[6]), always + web + debug);
    EXPECT_EQ(keysOf(kOpen[7]), always + web + debug);
}

TEST(ProjectKinds, APackageJsonOnlyCountsInAWebProject) {
    // A C++ project with a package.json beside it (a docs site, say) stays a C++ project.
    WebProject web;
    web.hasPackageJson = true;
    web.flavor = WebFlavor::SvelteKit;
    for (const char* profile : {"cpp", "c", "none", "folder"}) {
        const ProjectTools tools = projectTools(profile, web);
        EXPECT_FALSE(tools.packageJson) << profile;
        EXPECT_FALSE(tools.devServer) << profile;
        EXPECT_FALSE(tools.svelteKit) << profile;
        EXPECT_FALSE(toolbarGroupApplies("web", tools)) << profile;
    }
}

TEST(ProjectKinds, ToolchainInfoPutsTheProjectsToolsFirst) {
    auto used = [](const char* profile) {
        std::string out;
        for (const char* tool : {"gcc", "g++", "cmake", "make", "gdb", "node", "clangd", "git", "ninja"})
            if (toolchainToolUsed(tool, profile)) out += std::string(tool) + " ";
        return out;
    };
    EXPECT_EQ(used("web"), "node git ");
    EXPECT_EQ(used("cpp"), "gcc g++ cmake make gdb clangd git ninja ");
    EXPECT_EQ(used("c"), "gcc make gdb clangd git ");
    EXPECT_EQ(used("none"), "gcc g++ cmake make gdb node clangd git ninja ");
    EXPECT_EQ(used("folder"), used("none"));
}

namespace {

namespace fs = std::filesystem;

// A scratch project and bundled-tools folder with node packages that only have a package.json.
class WebToolchainTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = fs::temp_directory_path() / ("kevc-webtools-" + std::to_string(::getpid()));
        fs::remove_all(dir_);
        fs::create_directories(dir_ / "bin");
        std::ofstream(dir_ / "bin/pnpm") << "#!/bin/sh\n";
        fs::permissions(dir_ / "bin/pnpm", fs::perms::owner_all);
    }
    void TearDown() override { fs::remove_all(dir_); }

    void package(const fs::path& nodeModules, const std::string& name, const std::string& version) {
        fs::create_directories(nodeModules / name);
        std::ofstream(nodeModules / name / "package.json")
            << "{\"name\": \"" << name << "\", \"version\": \"" << version << "\"}";
    }
    const ToolInfo* find(const std::vector<ToolInfo>& tools, const std::string& name) {
        for (const ToolInfo& t : tools)
            if (t.name == name) return &t;
        return nullptr;
    }
    std::string names(const std::vector<ToolInfo>& tools) {
        std::string out;
        for (const ToolInfo& t : tools) out += t.name + " ";
        return out;
    }

    fs::path dir_;
};

} // namespace

TEST_F(WebToolchainTest, PlainTypeScriptUsesWhatComesWithKevCpp) {
    package(dir_ / "tools/node_modules", "typescript", "5.9.3");
    package(dir_ / "tools/node_modules", "typescript-language-server", "5.3.0");
    const auto tools = webToolchain(WebProject{}, dir_ / "app", dir_ / "tools", (dir_ / "bin").string(), std::nullopt);
    // No package manager without a package.json, and no Vite, debugger or browser without Vite.
    EXPECT_EQ(names(tools), "typescript typescript-language-server ");
    const ToolInfo* tsc = find(tools, "typescript");
    ASSERT_TRUE(tsc && tsc->found());
    EXPECT_EQ(tsc->version, "5.9.3");
    EXPECT_EQ(tsc->origin, "comes with Kev-C++");
    EXPECT_FALSE(tsc->runForVersion); // a folder: nothing to run for a version
}

TEST_F(WebToolchainTest, SvelteKitListsItsOwnPackagesAndTheDebugger) {
    package(dir_ / "app/node_modules", "vite", "7.1.2");
    package(dir_ / "tools/node_modules", "svelte-language-server", "0.18.5");
    package(dir_ / "tools/node_modules", "typescript-language-server", "5.3.0");
    fs::create_directories(dir_ / "tools/js-debug");
    WebProject web;
    web.hasPackageJson = true;
    web.flavor = WebFlavor::SvelteKit;
    web.packageManager = PackageManager::Pnpm;
    const auto tools =
        webToolchain(web, dir_ / "app", dir_ / "tools", (dir_ / "bin").string(), fs::path("/usr/bin/chromium"));
    EXPECT_EQ(names(tools),
              "pnpm vite svelte-check svelte-language-server typescript-language-server js-debug chromium ");

    const ToolInfo* pnpm = find(tools, "pnpm");
    ASSERT_TRUE(pnpm->found());
    EXPECT_EQ(*pnpm->path, dir_ / "bin/pnpm");
    EXPECT_TRUE(pnpm->runForVersion); // asked with --version, like Kev-C++'s own tools

    EXPECT_EQ(find(tools, "vite")->version, "7.1.2");
    EXPECT_EQ(find(tools, "vite")->origin, "this project's");
    // Not installed yet: the row says how to get it.
    const ToolInfo* check = find(tools, "svelte-check");
    EXPECT_FALSE(check->found());
    EXPECT_EQ(check->missing, "Not installed yet: Project → Install Dependencies");
    // The project has no language server of its own, so Kev-C++'s runs.
    EXPECT_EQ(find(tools, "svelte-language-server")->origin, "comes with Kev-C++");
    EXPECT_TRUE(find(tools, "js-debug")->found());
    EXPECT_EQ(*find(tools, "chromium")->path, fs::path("/usr/bin/chromium"));

    // With its own language server installed, that one is listed.
    package(dir_ / "app/node_modules", "svelte-language-server", "0.17.0");
    const auto again = webToolchain(web, dir_ / "app", dir_ / "tools", (dir_ / "bin").string(), std::nullopt);
    EXPECT_EQ(find(again, "svelte-language-server")->origin, "this project's");
    EXPECT_EQ(find(again, "svelte-language-server")->version, "0.17.0");
    // No browser found: the row stays, saying what's missing without one.
    const ToolInfo* browser = find(again, "Chromium-based browser");
    ASSERT_TRUE(browser);
    EXPECT_FALSE(browser->found());
}
