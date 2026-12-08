#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// git's view of the files in the Project tab: which are committed and pushed, committed but not pushed,
// changed, or new. Kev-C++ only shows this; committing and pushing are left to git in a terminal.
namespace kevc::git {

enum class FileState {
    Modified,   // changed since the last commit (staged or not)
    Added,      // new and staged
    Untracked,  // new, not in git yet
    Deleted,    // gone from the work tree or staged for removal
    Conflicted, // unmerged
};

// Paths are relative to the work tree's top folder, with "/" separators.
using Changes = std::map<std::string, FileState>;

// What `git status --branch` says about the checked-out branch.
struct Branch {
    bool hasCommits = false;  // false in a repository made with git init and nothing committed
    bool hasUpstream = false; // the branch tracks one (usually on a remote)
    int ahead = 0;            // commits the upstream doesn't have
};

struct Status {
    Changes changes;
    Branch branch;
};

// The command that lists the changes and the branch: run in the project folder.
std::vector<std::string> statusCommand();
// Its output (`git status --porcelain=v2 --branch -z --untracked-files=all`).
Status parseStatus(std::string_view output);

// The command that lists the files git tracks under the folder it runs in, named from the top.
std::vector<std::string> trackedCommand();
// The command that prints something if the repository has any remote branches.
std::vector<std::string> remotesCommand();
// The command that lists the files changed by commits no remote branch has (pushed anywhere counts).
std::vector<std::string> unpushedCommand();
// The NUL-separated names those print.
std::vector<std::string> parseNames(std::string_view output);

// How to find the committed files that aren't pushed, once git status has spoken.
enum class UnpushedQuery {
    None,         // nothing to ask: the upstream has every commit, or nothing is committed yet
    Log,          // ask unpushedCommand()
    RemotesFirst, // no upstream: ask remotesCommand(), and unpushedCommand() only if there are remotes
};
UnpushedQuery unpushedQuery(const Branch& branch);

struct Unpushed {
    bool everything = false;     // no remote has any commit (or there are no commits)
    std::set<std::string> files; // otherwise these files have commits that aren't pushed
};

// What the Project tab shows beside a file or folder. Later ones matter more: a folder shows the
// most pressing mark of what it holds.
enum class Mark {
    None,     // not in git (an ignored file, or a folder of them)
    Pushed,   // committed, and the commit is on a remote: a green check
    Unpushed, // committed, not pushed yet: an up arrow
    New,      // new, not committed yet (staged or not): a yellow star
    Edited,   // changed since the last commit: a pencil
    Conflict, // has merge conflicts
};
using Marks = std::map<std::string, Mark>;

// The marks of the files and folders inside `folder` (the open folder, relative to the top; "" for
// the top itself), keyed by paths relative to it. `tracked` names every tracked file in it.
Marks marks(const Status& status, const std::vector<std::string>& tracked, const Unpushed& unpushed,
            std::string_view folder);

// The kevc-* icon and the tooltip for a mark (nullptr for Mark::None).
const char* markIcon(Mark mark);
const char* markTooltip(Mark mark, bool folder);

// The command that finds the work tree's top folder and its .git folder (one per line).
std::vector<std::string> topLevelCommand();

} // namespace kevc::git
