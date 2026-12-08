#include "core/GitStatus.h"

#include <algorithm>
#include <charconv>

namespace kevc::git {

std::vector<std::string> statusCommand() {
    // -z: paths exactly as they are (no quoting); all untracked files, not just their folders;
    // --branch: the upstream and how far ahead of it the branch is, so pushes can be told apart.
    return {"git", "status", "--porcelain=v2", "--branch", "-z", "--untracked-files=all"};
}

std::vector<std::string> topLevelCommand() {
    return {"git", "rev-parse", "--show-toplevel", "--absolute-git-dir"};
}

std::vector<std::string> trackedCommand() {
    return {"git", "ls-files", "-z", "--full-name"};
}

std::vector<std::string> remotesCommand() {
    return {"git", "for-each-ref", "--count=1", "--format=%(refname)", "refs/remotes"};
}

std::vector<std::string> unpushedCommand() {
    // The commits HEAD has that no remote-tracking branch has, and only the files they touched.
    return {"git", "log", "--format=", "--name-only", "-z", "HEAD", "--not", "--remotes", "--"};
}

namespace {

// The rest of `entry` after `fields` space-separated fields (a path may hold spaces itself).
std::string_view afterFields(std::string_view entry, int fields) {
    size_t pos = 0;
    for (int i = 0; i < fields; ++i) {
        pos = entry.find(' ', pos);
        if (pos == std::string_view::npos) return {};
        ++pos;
    }
    return entry.substr(pos);
}

FileState stateOf(char x, char y) {
    if (x == 'D' || y == 'D') return FileState::Deleted;
    if (x == 'A') return FileState::Added;
    return FileState::Modified;
}

bool startsWith(std::string_view text, std::string_view prefix) {
    return text.substr(0, prefix.size()) == prefix;
}

} // namespace

Status parseStatus(std::string_view output) {
    Status status;
    size_t pos = 0;
    auto next = [&]() -> std::string_view {
        const size_t end = output.find('\0', pos);
        const std::string_view field = output.substr(pos, (end == std::string_view::npos ? output.size() : end) - pos);
        pos = end == std::string_view::npos ? output.size() : end + 1;
        return field;
    };
    while (pos < output.size()) {
        const std::string_view entry = next();
        if (entry.size() < 2) continue;
        if (entry[0] == '#') {
            if (startsWith(entry, "# branch.oid ")) status.branch.hasCommits = entry != "# branch.oid (initial)";
            else if (startsWith(entry, "# branch.upstream ")) status.branch.hasUpstream = true;
            else if (startsWith(entry, "# branch.ab +")) {
                const std::string_view n = entry.substr(13);
                std::from_chars(n.data(), n.data() + n.size(), status.branch.ahead);
            }
            continue;
        }
        const char kind = entry[0];
        if (kind == '?') {
            status.changes[std::string(entry.substr(2))] = FileState::Untracked;
        } else if (kind == 'u') {
            if (auto path = afterFields(entry, 10); !path.empty()) status.changes[std::string(path)] = FileState::Conflicted;
        } else if ((kind == '1' || kind == '2') && entry.size() > 4) {
            // "1 XY sub mH mI mW hH hI path"; a rename or copy ("2") has a score first and is
            // followed by the old path, which is no longer there.
            const std::string_view path = afterFields(entry, kind == '1' ? 8 : 9);
            if (kind == '2') next();
            if (!path.empty()) status.changes[std::string(path)] = stateOf(entry[2], entry[3]);
        }
        // '!' (ignored) only comes with --ignored.
    }
    return status;
}

std::vector<std::string> parseNames(std::string_view output) {
    std::vector<std::string> names;
    size_t pos = 0;
    while (pos < output.size()) {
        size_t end = output.find('\0', pos);
        if (end == std::string_view::npos) end = output.size();
        std::string_view name = output.substr(pos, end - pos);
        while (!name.empty() && name.front() == '\n') name.remove_prefix(1); // between git log's commits
        if (!name.empty()) names.emplace_back(name);
        pos = end + 1;
    }
    return names;
}

UnpushedQuery unpushedQuery(const Branch& branch) {
    if (!branch.hasCommits) return UnpushedQuery::None;
    if (branch.hasUpstream) return branch.ahead > 0 ? UnpushedQuery::Log : UnpushedQuery::None;
    return UnpushedQuery::RemotesFirst;
}

Marks marks(const Status& status, const std::vector<std::string>& tracked, const Unpushed& unpushed,
            std::string_view folder) {
    std::string prefix(folder);
    if (!prefix.empty() && prefix.back() != '/') prefix += '/';
    Marks out;
    // A file's mark, and every folder above it inside `folder` keeps the most pressing one.
    auto mark = [&](const std::string& path, Mark m, bool onDisk) {
        if (!startsWith(path, prefix) || path.size() == prefix.size()) return;
        const std::string rel = path.substr(prefix.size());
        if (onDisk) {
            Mark& own = out[rel];
            own = std::max(own, m);
        }
        for (size_t slash = rel.rfind('/'); slash != std::string::npos && slash > 0; slash = rel.rfind('/', slash - 1)) {
            Mark& above = out[rel.substr(0, slash)];
            if (above >= m) break; // so are the folders above that one
            above = m;
        }
    };
    const bool nothingPushed = unpushed.everything || !status.branch.hasCommits;
    for (const std::string& path : tracked) {
        if (status.changes.count(path)) continue;
        mark(path, nothingPushed || unpushed.files.count(path) ? Mark::Unpushed : Mark::Pushed, true);
    }
    for (const auto& [path, state] : status.changes) {
        switch (state) {
        case FileState::Modified: mark(path, Mark::Edited, true); break;
        case FileState::Added:
        case FileState::Untracked: mark(path, Mark::New, true); break;
        case FileState::Conflicted: mark(path, Mark::Conflict, true); break;
        case FileState::Deleted: mark(path, Mark::Edited, false); break; // its folder still changed
        }
    }
    return out;
}

const char* markIcon(Mark mark) {
    switch (mark) {
    case Mark::None: return nullptr;
    case Mark::Pushed: return "kevc-git-pushed";
    case Mark::Unpushed: return "kevc-git-unpushed";
    case Mark::New: return "kevc-git-new";
    case Mark::Edited: return "kevc-git-edited";
    case Mark::Conflict: return "kevc-git-conflict";
    }
    return nullptr;
}

const char* markTooltip(Mark mark, bool folder) {
    switch (mark) {
    case Mark::None: return nullptr;
    case Mark::Pushed: return folder ? "Everything in it is committed and pushed" : "Committed and pushed";
    case Mark::Unpushed: return folder ? "Holds commits that aren't pushed yet" : "Committed, not pushed yet";
    case Mark::New: return folder ? "Holds new files that aren't committed yet" : "New: not committed yet";
    case Mark::Edited: return folder ? "Holds changes that aren't committed yet" : "Changed since the last commit";
    case Mark::Conflict: return folder ? "Holds files with merge conflicts" : "Has merge conflicts";
    }
    return nullptr;
}

} // namespace kevc::git
