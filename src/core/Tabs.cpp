#include "core/Tabs.h"

namespace kevc::tabs {

std::vector<int> toClose(Group group, int count, int index) {
    std::vector<int> out;
    if (index < 0 || index >= count) return out;
    for (int i = 0; i < count; ++i) {
        bool closes = false;
        switch (group) {
        case Group::This: closes = i == index; break;
        case Group::Others: closes = i != index; break;
        case Group::Right: closes = i > index; break;
        case Group::Left: closes = i < index; break;
        case Group::All: closes = true; break;
        }
        if (closes) out.push_back(i);
    }
    return out;
}

std::string saveQuestion(const std::vector<std::string>& unsavedNames) {
    if (unsavedNames.size() == 1) return "Save changes to " + unsavedNames.front() + "?";
    return "Save changes to " + std::to_string(unsavedNames.size()) + " files?";
}

} // namespace kevc::tabs
