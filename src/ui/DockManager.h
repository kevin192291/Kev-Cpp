#pragma once

#include <gtkmm.h>

#include <string>
#include <utility>
#include <vector>

namespace kevc {

// Tool panels (Compiler, Run, Terminal, ...) that live in the bottom dock, the right dock, or a
// window of their own. Tabs can be dragged between docks or out of the window, or moved with the
// menu on the selected tab (a right-click on any tab opens it too). The arrangement and the bottom
// dock's height are saved in ~/.config/kev-cpp/layout.json.
class DockManager : public sigc::trackable {
public:
    enum class Area { Bottom, Right, Floating };

    // `rightPaned` holds the editor area (start) and `right` (end); it's used to size the right dock.
    // `bottomPaned` holds the editors (start) and `bottom` (end): the bottom dock's height.
    DockManager(Gtk::ApplicationWindow& main, Gtk::Notebook& bottom, Gtk::Notebook& right, Gtk::Paned& rightPaned,
                Gtk::Paned& bottomPaned);
    ~DockManager();

    // The docks may have a new width (the window, a pane beside them): their tabs show the names
    // that fit and icons for the rest (core/DockLayout), so the rows never scroll while icons fit.
    // `bottomWidth` is the bottom dock's new width when the caller knows it (the column it's in is
    // being laid out, and the dock itself hasn't been yet); -1 otherwise.
    void widthChanged(int bottomWidth = -1);

    // `icon` is a kevc-* icon name, shown on the panel's tab. A panel that isn't `remembered` (a custom
    // button's output, made when it first runs) isn't in panels() and its place isn't saved: it comes
    // in the bottom dock, and stays wherever it's moved for the rest of the session.
    void add(const std::string& id, const Glib::ustring& title, Gtk::Widget& widget, const char* icon,
             bool remembered = true);
    // A panel's name on its tab (the Compiler tab is Problems in a web project).
    void setTitle(const std::string& id, const Glib::ustring& title);
    void move(Gtk::Widget& widget, Area area);
    // Brings a panel to the front: selects its tab, opens the bottom dock if it's closed down to its
    // tabs, and raises its window if it floats. A closed panel comes back where it was.
    void show(Gtk::Widget& widget);
    // The bottom dock closed down to its row of tabs (the X at the row's end, View → Bottom Panel),
    // where a chevron opens it again; so do clicking one of its tabs, dragging its edge up, and
    // show(). Remembered in layout.json.
    bool bottomCollapsed() const { return bottomCollapsed_; }
    void setBottomCollapsed(bool collapsed);
    sigc::signal<void(bool collapsed)>& signalBottomCollapsedChanged() { return bottomCollapsedChanged_; }
    // Closed panels leave their dock; reopening one puts it back where it was.
    void setClosed(const std::string& id, bool closed);
    bool closed(const std::string& id) const;
    // Remembered panels' ids and titles, in the order they were added (for View → Panels).
    std::vector<std::pair<std::string, Glib::ustring>> panels() const;
    // A panel was closed or reopened, by its tab menu (byUser) or by code such as show().
    sigc::signal<void(const std::string& id, bool closed, bool byUser)>& signalClosedChanged() { return closedChanged_; }
    void resetLayout();
    void restoreLayout();
    // Dropping a panel tab anywhere on `area` that isn't a dock opens the panel in its own window.
    void acceptFloatingDrops(Gtk::Widget& area);

private:
    struct Panel {
        std::string id;
        Glib::ustring title;
        Gtk::Widget* widget;
        const char* icon;
        // Its tab in the dock it's in now, made anew each time it's attached: the whole label, the
        // name in it and the menu button. Null while it's closed.
        Gtk::Widget* tab = nullptr;
        Gtk::Label* tabText = nullptr;
        Gtk::MenuButton* tabMenu = nullptr;
        bool closed = false; // out of every dock; we hold a reference so it isn't destroyed
        Area lastArea = Area::Bottom; // where a closed panel comes back
        bool remembered = true;       // in layout.json and View → Panels
    };
    struct Floating {
        Gtk::Window* window;
        Gtk::Notebook* notebook;
    };

    void close(Panel& panel, bool byUser);
    void reopen(Panel& panel, bool byUser);
    Panel* find(Gtk::Widget& widget);
    Panel* find(const std::string& id);
    // The panel a drag carries (its widget, as a GValue), or nullptr.
    Panel* panelOf(const Glib::ValueBase& value);
    Gtk::Notebook* notebookOf(Gtk::Widget& widget);
    Area areaOf(const Gtk::Notebook* notebook) const;
    void setupNotebook(Gtk::Notebook& notebook);
    void attach(Panel& panel, Gtk::Notebook& notebook);
    Gtk::Widget& makeTabLabel(Panel& panel);
    Gtk::Notebook* newFloatingWindow(const Glib::ustring& title);
    void closeFloating(Gtk::Window* window, bool redock);
    void updateVisibility();
    // Names for the tabs that fit and the menu button on the selected one (`current`, or the
    // notebook's own current page when -1: it isn't updated yet while switch-page runs), in a row
    // `width` wide (the notebook's own width when -1). True if a tab changed.
    bool fitTabs(Gtk::Notebook& notebook, int current = -1, int width = -1);
    bool fitAllTabs();
    // Now with what's known, and again from idle once the tabs have their new sizes.
    void fitTabsSoon();
    void fitTabsFromIdle(int rounds);
    // Gives the bottom dock its height: the user's, or 30% of the column until they choose one;
    // only its tabs' when it's closed down to them.
    void sizeBottom();
    void placeBottom(); // sizeBottom() even when a chosen height has already been set
    // The pages, the least height and the X or chevron, for bottomCollapsed_.
    void applyBottomCollapsed();
    // Selects a panel's tab, leaving a closed-down bottom dock as it is (a right-click, a drop).
    void select(Gtk::Widget& widget);
    void saveLayoutSoon();
    void saveLayout();
    // Puts a panel into `to` before tab `position` (-1: at the end), from wherever it is.
    void moveTo(Gtk::Widget& widget, Gtk::Notebook& to, int position);
    // The tab a drop at (x, y) on `notebook` lands before, or -1 for the end.
    int dropPosition(Gtk::Notebook& notebook, double x, double y);
    bool isDock(const Gtk::Notebook* notebook) const;

    Gtk::ApplicationWindow& main_;
    Gtk::Notebook& bottom_;
    Gtk::Notebook& right_;
    Gtk::Paned& rightPaned_;
    Gtk::Paned& bottomPaned_;
    int bottomChosen_ = 0;    // the height the user dragged the bottom dock to; 0 until they do
    bool bottomPlaced_ = false;  // a chosen height has been applied in this window
    bool settingBottom_ = false; // sizeBottom() is moving the handle, not the user
    bool bottomCollapsed_ = false;
    // GtkNotebook's own stack of pages, below its row of tabs: hidden, the row is all that's left.
    Gtk::Widget* bottomPages_ = nullptr;
    Gtk::Button* bottomToggle_ = nullptr; // the design's button at the end of the row
    int bottomMinHeight_ = -1;            // the design's height-request, for the open dock
    sigc::signal<void(bool)> bottomCollapsedChanged_;
    bool pointerDown_ = false;   // a mouse button is held: a handle that moves now is being dragged
    GtkEventController* pointerWatch_ = nullptr; // on the main window; keeps pointerDown_
    gulong pointerWatchHandler_ = 0;
    // What surrounds a tab's icon and name, measured on laid-out tabs: the tab's own padding and
    // border, the space between two tabs, and the row's margin at each end. Until there's a row to
    // measure these are GTK's Default theme's (the theme Kev-C++ always uses): starting lower
    // would name one tab too many, and a row that scrolls can't be measured to find that out.
    int tabChrome_ = 24, tabGap_ = 8, tabInset_ = 8, tabMenuWidth_ = 24;
    sigc::connection fitIdle_;
    std::vector<Panel> panels_;
    std::vector<Floating> floating_;
    Glib::RefPtr<Gio::SimpleActionGroup> actions_;
    bool restoring_ = false;
    // Nothing is saved until the previous layout has been read back; otherwise the default layout
    // set up at startup could overwrite it first.
    bool restored_ = false;
    bool shuttingDown_ = false;
    bool rightSized_ = false;
    sigc::connection saveTimer_;
    sigc::signal<void(const std::string&, bool, bool)> closedChanged_;
};

} // namespace kevc
