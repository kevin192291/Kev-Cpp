#include "ui/ToolchainWindow.h"

#include "core/ProjectKinds.h"
#include "ui/Dialogs.h"

namespace kevc {

ToolchainWindow::ToolchainWindow(BaseObjectType* object, const Glib::RefPtr<Gtk::Builder>& builder, Gtk::Window& parent,
                                 const Toolchain& toolchain, const std::string& profile,
                                 const std::vector<ToolInfo>& projectTools)
    : ToolchainWindowUi(object, builder) {
    set_transient_for(parent);
    // The open project's tools first, under a line saying so; everything in one list with none open.
    struct Line {
        const ToolInfo* tool;
        const char* heading;
    };
    std::vector<Line> lines;
    std::vector<const ToolInfo*> unused;
    for (const ToolInfo& t : toolchain.tools()) {
        if (toolchainToolUsed(t.name, profile)) lines.push_back({&t, nullptr});
        else unused.push_back(&t);
    }
    for (const ToolInfo& t : projectTools) lines.push_back({&t, nullptr});
    if (!unused.empty()) {
        lines.insert(lines.begin(), {nullptr, "This project uses"});
        lines.push_back({nullptr, "Not used by this project"});
        for (const ToolInfo* t : unused) lines.push_back({t, nullptr});
    }

    std::vector<std::pair<Gtk::Label*, std::filesystem::path>> unknown; // versions to ask for
    // Row 0 holds the design's headings.
    int row = 1;
    for (const Line& line : lines) {
        if (line.heading) {
            auto* heading = Gtk::make_managed<Gtk::Label>(line.heading);
            heading->set_xalign(0.0f);
            heading->add_css_class("heading");
            heading->add_css_class("dim-label");
            heading->set_margin_top(row == 1 ? 4 : 14);
            tools_->attach(*heading, 0, row++, 3, 1);
            continue;
        }
        const ToolInfo& t = *line.tool;
        auto* name = Gtk::make_managed<Gtk::Label>(t.name);
        name->set_xalign(0.0f);
        name->set_valign(Gtk::Align::START);
        name->set_tooltip_text(Glib::ustring(t.required ? "Required: " : "Optional: ") + t.purpose);
        auto* kind = Gtk::make_managed<Gtk::Label>(!t.origin.empty() ? t.origin : t.required ? "required" : "optional");
        kind->set_xalign(0.0f);
        kind->add_css_class("dim-label");
        kind->add_css_class("caption");
        auto* nameBox = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
        nameBox->append(*name);
        nameBox->append(*kind);

        auto* where = Gtk::make_managed<Gtk::Label>();
        where->set_xalign(0.0f);
        where->set_valign(Gtk::Align::START);
        where->set_wrap(true);
        where->set_selectable(true);
        if (t.found()) {
            where->set_text(t.path->string());
        } else {
            // What it's for says what's missing without it.
            where->set_text(t.missing.empty() ? "Not found: " + t.purpose : t.missing + ". For " + t.purpose + ".");
            if (t.required) where->add_css_class("error");
            else where->add_css_class("dim-label");
        }
        auto* version = Gtk::make_managed<Gtk::Label>(t.version);
        if (t.found() && t.version.empty() && t.runForVersion) {
            version->set_text("…");
            unknown.emplace_back(version, *t.path);
        }
        version->set_xalign(0.0f);
        version->set_valign(Gtk::Align::START);
        version->set_wrap(true);
        version->set_max_width_chars(30);
        version->set_selectable(true);
        version->add_css_class("dim-label");

        tools_->attach(*nameBox, 0, row);
        tools_->attach(*where, 1, row);
        tools_->attach(*version, 2, row);
        ++row;
    }
    // Asked here, not at startup, and on a thread: gdb alone takes a moment to answer --version.
    versions_.start([this, unknown](const std::atomic<bool>& cancelled, const BackgroundJob::Post& post) {
        for (size_t i = 0; i < unknown.size(); ++i) {
            if (cancelled) return;
            const bool last = i + 1 == unknown.size();
            post([this, label = unknown[i].first, version = toolVersion(unknown[i].second), last] {
                label->set_text(version);
                // Sized for "…", the list would cut off the rows that wrapped: as tall as it now needs.
                if (last) set_default_size(get_width(), -1);
            });
        }
    });
    closeOnEscape(*this);
    deleteWhenHidden(this);
    close_->grab_focus();
}

void ToolchainWindow::on_close_clicked() {
    set_visible(false);
}

} // namespace kevc
