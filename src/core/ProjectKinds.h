#pragma once

#include "core/Project.h"
#include "core/Toolchain.h"
#include "core/WebProject.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kevc {

class Settings;

// Facts about each project kind that are used all over the IDE, in one table, so a new kind is
// mostly a new row here.
struct KindTraits {
    const char* label;       // shown in the title bar, e.g. "C++ · CMake"
    const char* profile;     // key for toolbar and panel defaults (see profileFor)
    const char* standard;    // default language standard
    const char* newFileName; // New Source File suggestion
    const char* gitignore;   // written for new projects
};

const KindTraits& traitsOf(ProjectKind kind);

// What toolbars and panels show by default depends on what is open: "none", "folder" (a plain
// folder), or the project kind's profile ("cpp", "c", "web").
std::string profileFor(const Project* project, bool folderOpen);

// Which tools what's open uses. Everything that shows for some projects only asks this: toolbar
// groups and buttons, menu sections, panels, the Debug panel's GDB Console, the Watches tab. So a C
// or C++ project never shows web things (dev server, npm, tests, traces), a web project never the
// compiler's or gdb's (Debug/Release, Clean, compiler options, the GDB Console), and a project
// shows nothing for a tool it can't use: plain TypeScript has no debugger (js-debug launches Vite),
// and npm's commands wait for a package.json. What doesn't apply is hidden, not greyed out, and
// left out of View → Toolbars and Panels.
struct ProjectTools {
    bool compiler = false;    // gcc/g++ through CMake or Make: Compile, Clean, Debug/Release, Project Options
    bool gdb = false;         // the Debug panel's GDB Console
    bool debugger = false;    // gdb, or js-debug in a web project that uses Vite
    bool webBuild = false;    // Check Types, Run in the browser, Production Build
    bool devServer = false;   // the bundled dev server, or the project's Vite
    bool packageJson = false; // Install Dependencies, Packages, Run Tests, Scripts
    bool svelteKit = false;   // Environment, Traces, Routes, Running Servers

    bool builds() const { return compiler || webBuild; }
    bool operator==(const ProjectTools&) const = default;
};

// `profile` is profileFor()'s; `web` only matters for the "web" profile. Nothing or a plain folder
// open uses none of them: the window shows its file and edit commands and the Terminal until a
// project opens.
ProjectTools projectTools(const std::string& profile, const WebProject& web);

bool toolbarGroupApplies(const std::string& group, const ProjectTools& tools);
bool panelApplies(const std::string& panel, const ProjectTools& tools);

// The Welcome tab's list of keys: the ones that work whatever is open, then the open project's own.
// F9 reads "check types" in a web project and "compile" in a C or C++ one, and with nothing to
// build or debug those lines are left out.
struct KeyHint {
    std::string keys, does;
    bool operator==(const KeyHint&) const = default;
};
std::vector<KeyHint> welcomeKeys(const ProjectTools& tools);

// Tools → Toolchain Info lists the open project's tools first, the rest under "Not used by this
// project". Whether projects of `profile` use one of Toolchain's programs ("g++", "node", …); with
// nothing or a plain folder open, all of them.
bool toolchainToolUsed(const std::string& tool, const std::string& profile);

// A web project's own tools, for Toolchain Info: its package manager, and the Node programs that
// check, serve and debug it. Each says whose it is (the project's node_modules, or the copy that
// comes with Kev-C++ in `toolsDir`) and the version its package.json states. `browser` is the
// Chromium-based browser js-debug would use (dap::findChrome), if there is one.
std::vector<ToolInfo> webToolchain(const WebProject& web, const std::filesystem::path& root,
                                   const std::filesystem::path& toolsDir, const std::string& pathList,
                                   const std::optional<std::filesystem::path>& browser);

// Toolbar groups and panels are Auto (the profile's default), Shown or Hidden, set per profile in
// settings under /toolbars/<group>/<profile> and /panels/<id>/<profile>.
bool toolbarGroupShown(const Settings& settings, const std::string& group, const std::string& profile);
void setToolbarGroupShown(Settings& settings, const std::string& group, const std::string& profile, bool shown);
bool panelShown(const Settings& settings, const std::string& panel, const std::string& profile);
void setPanelShown(Settings& settings, const std::string& panel, const std::string& profile, bool shown);

} // namespace kevc
