// MainWindow's side of Tools → Custom Buttons: the project's own buttons on the toolbar's top row
// and in the Tools menu, each running a command line in the project folder (core/CustomButtons).

#include "app/MainWindow.h"

#include "ui/CustomButtonsDialog.h"

#include <glib.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace kevc {

namespace {

// GMenu labels take '_' as a mnemonic; a button's text is shown as it was typed.
Glib::ustring menuLabel(const std::string& text) {
    Glib::ustring out;
    for (const char c : text) {
        out += c;
        if (c == '_') out += '_';
    }
    return out;
}

// What a program started on its own said with its exit status, for the status bar.
std::string exitReason(int status) {
    if (WIFEXITED(status)) {
        const int code = WEXITSTATUS(status);
        if (code == 127) return "command not found (exit code 127)";
        if (code == 126) return "not executable (exit code 126)";
        return "exit code " + std::to_string(code);
    }
    if (WIFSIGNALED(status)) return "stopped by signal " + std::to_string(WTERMSIG(status));
    return "ended";
}

} // namespace

const std::vector<CustomButton>& MainWindow::customButtons() const {
    static const std::vector<CustomButton> none;
    return session_ ? session_->project().customButtons : none;
}

void MainWindow::setupCustomButtons() {
    customButtonWidgets_ = {customButton1_, customButton2_, customButton3_, customButton4_, customButton5_};
    for (size_t i = 0; i < customButtonWidgets_.size(); ++i)
        customButtonWidgets_[i]->signal_clicked().connect([this, i] { runCustomButton(int(i)); });
    // Right-clicking one offers the dialog, so the buttons say where they're changed.
    customPopover_.set_menu_model(customButtonMenu_);
    customPopover_.set_has_arrow(false);
    customPopover_.set_halign(Gtk::Align::START);
    customPopover_.set_position(Gtk::PositionType::BOTTOM);
    customPopover_.set_parent(*customGroup_);
    auto rightClick = Gtk::GestureClick::create();
    rightClick->set_button(GDK_BUTTON_SECONDARY);
    rightClick->signal_pressed().connect([this, gesture = rightClick.get()](int, double x, double y) {
        gesture->set_state(Gtk::EventSequenceState::CLAIMED);
        customPopover_.set_pointing_to(Gdk::Rectangle(int(x), int(y), 1, 1));
        customPopover_.popup();
    });
    customGroup_->add_controller(rightClick);
    refreshCustomButtons();
}

void MainWindow::refreshCustomButtons() {
    const auto& buttons = customButtons();
    bool any = false;
    for (size_t i = 0; i < customButtonWidgets_.size(); ++i) {
        Gtk::Button* widget = customButtonWidgets_[i];
        const bool shown = i < buttons.size() && buttons[i].onToolbar;
        widget->set_visible(shown);
        any = any || shown;
        if (!shown) continue;
        widget->set_label(buttons[i].text);
        // A long text is cut short on the toolbar; the tooltip has the command.
        if (auto* label = dynamic_cast<Gtk::Label*>(widget->get_child())) {
            label->set_ellipsize(Pango::EllipsizeMode::END);
            label->set_max_width_chars(24);
        }
    }
    customGroup_->set_visible(any);
    // The Tools menu lists every button, on the toolbar or not.
    toolsCustomSection_->remove_all();
    for (size_t i = 0; i < buttons.size(); ++i) {
        auto item = Gio::MenuItem::create(menuLabel(buttons[i].text), "");
        item->set_action_and_target("win.custom-button", Glib::Variant<int>::create(int(i)));
        toolsCustomSection_->append_item(item);
    }
    updateCustomButtons();
    updateToolbarRows();
}

void MainWindow::updateCustomButtons() {
    if (customButtonWidgets_[0] == nullptr) return; // still building the window
    const auto& buttons = customButtons();
    const auto tabs = customOutputTabs();
    for (size_t i = 0; i < customButtonWidgets_.size() && i < buttons.size(); ++i) {
        Gtk::Button* widget = customButtonWidgets_[i];
        const bool running = custom::runningTab(tabs, buttons[i].command, folder_) >= 0;
        if (running) widget->add_css_class("kevc-running");
        else widget->remove_css_class("kevc-running");
        widget->set_tooltip_text(custom::tooltip(buttons[i], running));
    }
}

std::vector<custom::OutputTab> MainWindow::customOutputTabs() const {
    std::vector<custom::OutputTab> tabs;
    for (const auto& out : customOutputs_) tabs.push_back({out.command, out.root, out.pane->childRunning()});
    return tabs;
}

void MainWindow::closeCustomOutputs() {
    for (auto& out : customOutputs_) {
        if (out.pane->childRunning()) out.pane->stopChild();
        docks_->setClosed(out.id, true); // a click on its button brings it back
    }
}

void MainWindow::showCustomButtons() {
    if (!session_) {
        setStatus("Custom buttons belong to a project: open one first");
        return;
    }
    const std::string where =
        session_->projectFile().empty()
            ? "This folder has no Kev-C++ project file (it opened from its package.json), so these buttons are kept "
              "on this computer only."
            : "Saved in " + session_->projectFile().filename().string() +
                  ", so the buttons go with the project to other computers.";
    auto saved = [this](std::vector<CustomButton> buttons) {
        if (!session_) return;
        session_->project().customButtons = std::move(buttons);
        saveProjectUi(); // the .kevc, or a web folder's remembered state
        refreshCustomButtons();
        updateMenus();
        const size_t n = customButtons().size();
        setStatus(n == 0   ? std::string("No custom buttons")
                  : n == 1 ? std::string("1 custom button saved")
                           : std::to_string(n) + " custom buttons saved");
    };
    auto* dialog = CustomButtonsDialog::create(*this, customButtons(), where, saved);
    dialog->present();
}

void MainWindow::runCustomButton(int index) {
    const auto& buttons = customButtons();
    if (!session_ || index < 0 || index >= int(buttons.size())) return;
    const CustomButton button = buttons[index];
    // A second click on a running button stops it, as the Run button's Stop does. Each button's output
    // has a tab of its own, so the Run tab stays free: a tool such as a tilemap editor stays open while
    // the program is built, run and debugged.
    const custom::Click click = custom::click(customOutputTabs(), button.command, folder_);
    if (click.stop) {
        customOutputs_[click.tab].pane->stopChild();
        setStatus("Stopping " + button.text + "…");
        return;
    }
    if (!button.showOutput) {
        launchCustomButton(button);
        return;
    }
    runCustomButtonInTab(button, click.tab);
}

void MainWindow::runCustomButtonInTab(const CustomButton& button, int tab) {
    if (tab < 0) {
        CustomOutput out{TerminalPane::create(), "custom-" + std::to_string(customOutputs_.size() + 1), {}, {}};
        docks_->add(out.id, button.text, *out.pane, "kevc-terminal", false);
        customOutputs_.push_back(std::move(out));
        tab = int(customOutputs_.size()) - 1;
    }
    CustomOutput& out = customOutputs_[tab];
    out.command = button.command;
    out.root = folder_;
    docks_->setTitle(out.id, button.text);
    showBottomPage(*out.pane);
    out.pane->runProgram(custom::shellCommand(button.command), session_->root(),
                         [this, text = button.text, root = folder_](const std::string& outcome) {
                             // Stopped because its project closed: the status bar has moved on.
                             if (root == folder_) setStatus(text + ": " + outcome);
                             updateToolbar();
                         });
    out.pane->focusTerminal();
    setStatus("Running " + button.command + "…");
    updateToolbar();
}

void MainWindow::launchCustomButton(const CustomButton& button) {
    std::vector<std::string> argv = custom::shellCommand(button.command);
    std::vector<char*> args;
    for (auto& a : argv) args.push_back(a.data());
    args.push_back(nullptr);
    GPid pid = 0;
    GError* error = nullptr;
    // A session of its own: it isn't stopped with Kev-C++'s children and outlives the IDE, as a program
    // started from the desktop would.
    const bool started = g_spawn_async(
        session_->root().c_str(), args.data(), nullptr,
        GSpawnFlags(G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDIN_FROM_DEV_NULL | G_SPAWN_STDOUT_TO_DEV_NULL),
        [](gpointer) { setsid(); }, nullptr, &pid, &error);
    if (!started) {
        setStatus("Couldn't start " + button.text + ": " + (error ? error->message : "unknown error"));
        if (error) g_error_free(error);
        return;
    }
    // Only a failure is reported: a program with a window keeps running long after this.
    std::weak_ptr<int> alive = lifetime_;
    Glib::signal_child_watch().connect(
        [this, alive, text = button.text](GPid child, int status) {
            g_spawn_close_pid(child);
            if (alive.expired()) return;
            if (!(WIFEXITED(status) && WEXITSTATUS(status) == 0))
                setStatus(text + " failed: " + exitReason(status) +
                          ". Tick its Output tab box (Tools → Custom Buttons) to see its output");
        },
        pid);
    setStatus("Started " + button.text + " (" + button.command + ")");
}

} // namespace kevc
