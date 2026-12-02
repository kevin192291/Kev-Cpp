#include "core/ProjectKinds.h"

#include "core/Settings.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <fstream>
#include <string_view>

namespace kevc {

namespace {

// Toolbar groups and panels that only make sense for some kinds of project; everything else is
// shown for every profile unless the user hides it.
struct Default {
    std::string_view id;
    std::array<std::string_view, 2> profiles; // the profiles it is shown for
};
constexpr std::array kToolbarDefaults{
    Default{"web", {"web", ""}},
};
constexpr std::array kPanelDefaults{
    Default{"dev-server", {"web", ""}},
    Default{"env", {"web", ""}},
    Default{"tests", {"web", ""}},
    Default{"traces", {"web", ""}},
    Default{"deps", {"web", ""}},
};

template <typename Table>
bool shownByDefault(const Table& table, const std::string& id, const std::string& profile) {
    for (const auto& d : table)
        if (d.id == id) return std::find(d.profiles.begin(), d.profiles.end(), profile) != d.profiles.end();
    return true;
}

bool resolve(const Settings& settings, const std::string& key, bool fallback) {
    const std::string v = settings.getString(key, "auto");
    if (v == "shown") return true;
    if (v == "hidden") return false;
    return fallback;
}

// With no project open, Dev-C++ shows its compile and debug buttons greyed out, and so does Kev-C++.
// False would hide them (and the Execute and Debug menus' commands) until a project opens.
constexpr bool kNoProjectLooksNative = true;

// Group and panel ids are plain words, so they're safe as JSON pointer segments.
std::string key(const char* section, const std::string& id, const std::string& profile) {
    return std::string("/") + section + "/" + id + "/" + profile;
}

} // namespace

const KindTraits& traitsOf(ProjectKind kind) {
    static const KindTraits cpp{"C++ · CMake", "cpp", "20", "src/untitled.cpp", "build/\n.cache/\ncompile_commands.json\n"};
    // .cache/ holds clangd's background index; compile_commands.json is generated.
    static const KindTraits c{"C · Make", "c", "17", "src/untitled.c", "build/\n.cache/\ncompile_commands.json\n"};
    static const KindTraits web{"TypeScript", "web", "20", "src/untitled.ts", "node_modules/\n"};
    switch (kind) {
    case ProjectKind::Cpp: return cpp;
    case ProjectKind::C: return c;
    case ProjectKind::WebTs: return web;
    }
    return cpp;
}

std::string profileFor(const Project* project, bool folderOpen) {
    if (project) return traitsOf(project->kind).profile;
    return folderOpen ? "folder" : "none";
}

ProjectTools projectTools(const std::string& profile, const WebProject& web) {
    ProjectTools tools;
    if (profile == "web") {
        tools.webBuild = tools.devServer = true;
        tools.packageJson = web.hasPackageJson;
        tools.debugger = web.usesVite(); // js-debug's root session launches the project's Vite
        tools.svelteKit = web.flavor == WebFlavor::SvelteKit;
    } else if (profile == "cpp" || profile == "c") {
        tools.compiler = tools.gdb = tools.debugger = true;
    } else {
        // Nothing to build or debug yet: MainWindow greys these out until a project opens.
        tools.compiler = tools.gdb = tools.debugger = kNoProjectLooksNative;
    }
    return tools;
}

bool toolbarGroupApplies(const std::string& group, const ProjectTools& tools) {
    if (group == "build") return tools.builds();
    if (group == "debug") return tools.debugger;
    if (group == "project") return tools.compiler; // Project Options: compiler and linker
    if (group == "web") return tools.devServer;    // its npm buttons also need a package.json
    return true;                                   // File and Edit
}

bool panelApplies(const std::string& panel, const ProjectTools& tools) {
    if (panel == "compiler" || panel == "compile-log" || panel == "run") return tools.builds();
    if (panel == "debug") return tools.debugger;
    if (panel == "dev-server") return tools.devServer;
    if (panel == "tests" || panel == "deps") return tools.packageJson;
    if (panel == "env" || panel == "traces") return tools.svelteKit;
    return true; // the Terminal
}

bool toolchainToolUsed(const std::string& tool, const std::string& profile) {
    const bool cpp = profile == "cpp", c = profile == "c", web = profile == "web";
    if (!cpp && !c && !web) return true;
    if (tool == "git") return true; // the Project tab's change marks, whatever the project
    if (tool == "node") return web;
    if (tool == "g++" || tool == "cmake" || tool == "ninja") return cpp;
    // (CMake uses make when there's no ninja.)
    if (tool == "gcc" || tool == "make" || tool == "gdb" || tool == "clangd") return cpp || c;
    return true; // one this table doesn't know yet goes with the project's
}

namespace {

constexpr const char* kProjects = "this project's";
constexpr const char* kBundled = "comes with Kev-C++";

// A node package's row: its folder, and the version its package.json states.
ToolInfo nodePackage(const std::string& name, const char* purpose, const std::filesystem::path& dir,
                     const char* origin) {
    ToolInfo tool;
    tool.name = name;
    tool.purpose = purpose;
    tool.origin = origin;
    tool.runForVersion = false;
    if (origin == kProjects) tool.missing = "Not installed yet: Project → Install Dependencies";
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return tool;
    tool.path = dir;
    std::ifstream in(dir / "package.json");
    try {
        tool.version = nlohmann::json::parse(in).value("version", "");
    } catch (const std::exception&) {
        // No version to show.
    }
    return tool;
}

} // namespace

std::vector<ToolInfo> webToolchain(const WebProject& web, const std::filesystem::path& root,
                                   const std::filesystem::path& toolsDir, const std::string& pathList,
                                   const std::optional<std::filesystem::path>& browser) {
    namespace fs = std::filesystem;
    const fs::path mine = root / "node_modules", bundled = toolsDir / "node_modules";
    std::vector<ToolInfo> out;
    if (web.hasPackageJson) {
        ToolInfo manager;
        manager.name = web.packageManagerName();
        manager.purpose = "installs the project's packages";
        manager.origin = "on your PATH";
        manager.path = findInPath(manager.name, pathList);
        out.push_back(std::move(manager));
    }
    if (web.usesVite())
        out.push_back(nodePackage("vite", "the dev server (F10) and the production build", mine / "vite", kProjects));
    if (web.svelte()) {
        out.push_back(nodePackage("svelte-check", "Check Types (F9)", mine / "svelte-check", kProjects));
        // LspManager runs the project's own language server where it has one.
        std::error_code ec;
        const bool own = fs::is_directory(mine / "svelte-language-server", ec);
        out.push_back(nodePackage("svelte-language-server", "IntelliSense in .svelte files",
                                  (own ? mine : bundled) / "svelte-language-server", own ? kProjects : kBundled));
    } else {
        out.push_back(nodePackage("typescript", "Check Types (F9)", bundled / "typescript", kBundled));
    }
    out.push_back(nodePackage("typescript-language-server", "IntelliSense in TypeScript and JavaScript",
                              bundled / "typescript-language-server", kBundled));
    if (web.usesVite()) {
        ToolInfo debugger;
        debugger.name = "js-debug";
        debugger.purpose = "the debugger (F5)";
        debugger.origin = kBundled;
        debugger.runForVersion = false;
        std::error_code ec;
        if (fs::is_directory(toolsDir / "js-debug", ec)) debugger.path = toolsDir / "js-debug";
        out.push_back(std::move(debugger));

        ToolInfo chrome;
        chrome.name = browser ? browser->filename().string() : "Chromium-based browser";
        chrome.purpose = "breakpoints in browser code (server code is debugged without one)";
        chrome.origin = "optional";
        chrome.runForVersion = false;
        chrome.path = browser;
        out.push_back(std::move(chrome));
    }
    return out;
}

bool toolbarGroupShown(const Settings& settings, const std::string& group, const std::string& profile) {
    return resolve(settings, key("toolbars", group, profile), shownByDefault(kToolbarDefaults, group, profile));
}

void setToolbarGroupShown(Settings& settings, const std::string& group, const std::string& profile, bool shown) {
    settings.set(key("toolbars", group, profile), shown ? "shown" : "hidden");
}

bool panelShown(const Settings& settings, const std::string& panel, const std::string& profile) {
    return resolve(settings, key("panels", panel, profile), shownByDefault(kPanelDefaults, panel, profile));
}

void setPanelShown(Settings& settings, const std::string& panel, const std::string& profile, bool shown) {
    settings.set(key("panels", panel, profile), shown ? "shown" : "hidden");
}

} // namespace kevc
