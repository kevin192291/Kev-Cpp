#include "core/StatusText.h"

namespace kevc::statustext {

std::string counted(int count, std::string_view noun) {
    return std::to_string(count) + " " + std::string(noun) + (count == 1 ? "" : "s");
}

std::string cursor(int line, int column, int selected) {
    std::string out = "Ln " + std::to_string(line) + ", Col " + std::to_string(column);
    if (selected > 0) out += " (" + std::to_string(selected) + " selected)";
    return out;
}

std::string projectChip(const std::string& name, const std::string& kind, const std::string& detail) {
    if (name.empty()) return {};
    return name + " · " + (kind.empty() ? "Folder" : kind) + (detail.empty() ? "" : " · " + detail);
}

} // namespace kevc::statustext
