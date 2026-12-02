#pragma once

#include <string>
#include <string_view>

// The wording of the status bar: counts after a build, where the cursor is, what's open.
namespace kevc::statustext {

// A count with its noun: "1 error", "2 errors", "0 warnings". `noun` is the singular; the plural
// adds an s, which fits every noun the status bar counts.
std::string counted(int count, std::string_view noun);

// The cursor's place in the current editor, lines and columns counted from 1: "Ln 12, Col 5", and
// with text selected "Ln 12, Col 5 (34 selected)".
std::string cursor(int line, int column, int selected);

// What's open, at the status bar's right end: "cppapp · C++ · CMake · Debug", "shop · SvelteKit ·
// pnpm". `kind` is the project kind's label, empty for a folder that isn't a project ("notes ·
// Folder"); `detail` is what a build would use (Debug or Release, a web project's package manager),
// or empty. Empty with nothing open.
std::string projectChip(const std::string& name, const std::string& kind, const std::string& detail = {});

} // namespace kevc::statustext
