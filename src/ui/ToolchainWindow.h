#pragma once

#include "ui/ToolchainWindow.ui.h"

#include "core/Toolchain.h"
#include "process/BackgroundJob.h"

namespace kevc {

// Tools → Toolchain Info: each program Kev-C++ uses, where it was found and its version (asked for
// when the window opens). Its layout is ToolchainWindow.ui (edit it on Kev-C++'s Design page); this
// class fills in the rows, one per tool, below the design's headings. With a project open, the
// tools it uses come first (`profile` is its profileFor(), `projectTools` its own, such as a web
// project's Vite) and the rest under "Not used by this project": a web project doesn't open on
// gcc and gdb. It deletes itself when closed.
class ToolchainWindow : public ToolchainWindowUi {
public:
    static ToolchainWindow* create(Gtk::Window& parent, const Toolchain& toolchain, const std::string& profile,
                                   const std::vector<ToolInfo>& projectTools) {
        return ToolchainWindowUi::create<ToolchainWindow>(parent, toolchain, profile, projectTools);
    }
    ToolchainWindow(BaseObjectType* object, const Glib::RefPtr<Gtk::Builder>& builder, Gtk::Window& parent,
                    const Toolchain& toolchain, const std::string& profile, const std::vector<ToolInfo>& projectTools);

protected:
    void on_close_clicked() override;

private:
    BackgroundJob versions_; // each tool's --version; cancelled before the labels go
};

} // namespace kevc
