#include "ui/DockManager.h"

#include "core/DockLayout.h"
#include "ui/IconWidgets.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace kevc {

namespace {

constexpr int kRightDockWidth = 420;

fs::path layoutFile() {
    return fs::path(Glib::get_user_config_dir()) / "kev-cpp" / "layout.json";
}

// The saved layout; an empty object when there's none or it's damaged (the default layout then).
nlohmann::json readLayout() {
    std::ifstream in(layoutFile());
    if (!in) return nlohmann::json::object();
    try {
        nlohmann::json layout = nlohmann::json::parse(in);
        if (layout.is_object()) return layout;
    } catch (const std::exception&) {
    }
    return nlohmann::json::object();
}

// A widget's width with its padding and border, and where its left edge is in `in`.
bool boundsIn(Gtk::Widget& widget, Gtk::Widget& in, double& x, double& width) {
    graphene_rect_t r;
    if (!widget.get_mapped() || !gtk_widget_compute_bounds(widget.gobj(), in.gobj(), &r)) return false;
    x = r.origin.x;
    width = r.size.width;
    return true;
}

// GtkNotebook keeps its pages in a GtkStack of its own beside the header with the tabs: its child
// in GTK 4.14, inside a box in some other versions. Not public API, so a GTK that's arranged
// differently gets nullptr, and a closed-down bottom dock is then only as small as its panels allow.
Gtk::Widget* pageStack(Gtk::Notebook& notebook) {
    for (Gtk::Widget* child = notebook.get_first_child(); child; child = child->get_next_sibling()) {
        if (GTK_IS_STACK(child->gobj())) return child;
        for (Gtk::Widget* inner = child->get_first_child(); inner; inner = inner->get_next_sibling())
            if (GTK_IS_STACK(inner->gobj())) return inner;
    }
    return nullptr;
}

const char* areaName(DockManager::Area area) {
    switch (area) {
    case DockManager::Area::Bottom: return "bottom";
    case DockManager::Area::Right: return "right";
    case DockManager::Area::Floating: return "window";
    }
    return "bottom";
}

} // namespace

DockManager::DockManager(Gtk::ApplicationWindow& main, Gtk::Notebook& bottom, Gtk::Notebook& right,
                         Gtk::Paned& rightPaned, Gtk::Paned& bottomPaned)
    : main_(main), bottom_(bottom), right_(right), rightPaned_(rightPaned), bottomPaned_(bottomPaned) {
    // Read now, not with the rest of the layout from idle: the dock gets its height in the window's
    // first layout, and a saved height applied later would show as a jump.
    const nlohmann::json saved = readLayout();
    if (auto it = saved.find("bottomHeight"); it != saved.end() && it->is_number_integer())
        bottomChosen_ = std::max(0, it->get<int>());
    bottomCollapsed_ = saved.value("bottomCollapsed", false);
    bottomPages_ = pageStack(bottom_);
    bottomToggle_ = dynamic_cast<Gtk::Button*>(bottom_.get_action_widget(Gtk::PackType::END));
    int width = -1;
    bottom_.get_size_request(width, bottomMinHeight_);
    applyBottomCollapsed();
    // The paned's largest position follows its height: the dock is sized when the column first has
    // one, and again as the window changes while the 30% default still applies.
    bottomPaned_.property_max_position().signal_changed().connect(sigc::mem_fun(*this, &DockManager::sizeBottom));
    bottom_.property_visible().signal_changed().connect(sigc::mem_fun(*this, &DockManager::sizeBottom));
    // The handle moving while a mouse button is down is the user choosing a height. It also moves
    // when the window is resized or is too small for both; those aren't choices to remember.
    // (gtkmm 4.10 has no wrapper for the legacy controller, the one that sees every event.)
    pointerWatch_ = gtk_event_controller_legacy_new();
    gtk_event_controller_set_propagation_phase(pointerWatch_, GTK_PHASE_CAPTURE);
    auto onEvent = +[](GtkEventControllerLegacy*, GdkEvent* event, gpointer self) -> gboolean {
        bool& down = static_cast<DockManager*>(self)->pointerDown_;
        const GdkEventType type = gdk_event_get_event_type(event);
        const guint buttons = GDK_BUTTON1_MASK | GDK_BUTTON2_MASK | GDK_BUTTON3_MASK;
        if (type == GDK_BUTTON_PRESS) down = true;
        else if (type == GDK_BUTTON_RELEASE) down = false;
        // A release that went elsewhere (a tab dropped on another window) mustn't leave it set.
        else if (type == GDK_MOTION_NOTIFY && !(gdk_event_get_modifier_state(event) & buttons)) down = false;
        return FALSE; // only watching
    };
    pointerWatchHandler_ = g_signal_connect(pointerWatch_, "event", G_CALLBACK(onEvent), this);
    // The window owns it; our own reference keeps it to disconnect from, since a window that's
    // closing drops its controllers before we go.
    gtk_widget_add_controller(GTK_WIDGET(main_.gobj()), GTK_EVENT_CONTROLLER(g_object_ref(pointerWatch_)));
    bottomPaned_.property_position().signal_changed().connect([this] {
        const int column = bottomPaned_.get_height();
        if (settingBottom_ || !pointerDown_ || shuttingDown_ || column <= 0 || !bottom_.get_visible()) return;
        if (bottomCollapsed_) {
            // At its lowest the handle is where sizeBottom() pinned it; above that, the user is
            // dragging the closed dock's edge up, which opens it. The drag goes on setting its height.
            if (bottomPaned_.get_position() >= bottomPaned_.property_max_position().get_value()) return;
            bottomCollapsed_ = false;
            applyBottomCollapsed();
            saveLayoutSoon();
            bottomCollapsedChanged_.emit(false);
        }
        const int height = column - bottomPaned_.get_position();
        if (height <= 0 || height == bottomChosen_) return;
        bottomChosen_ = height;
        bottomPlaced_ = true;
        saveLayoutSoon();
    });
    rightPaned_.property_position().signal_changed().connect([this] { widthChanged(); });
    actions_ = Gio::SimpleActionGroup::create();
    actions_->add_action_with_parameter("move", Glib::VARIANT_TYPE_STRING, [this](const Glib::VariantBase& v) {
        // "<panel id>:<bottom|right|window>"
        const std::string arg = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(v).get();
        const auto colon = arg.rfind(':');
        Panel* panel = find(arg.substr(0, colon));
        if (!panel) return;
        const std::string where = arg.substr(colon + 1);
        // Defer: the menu that triggered this lives in the tab being moved.
        Gtk::Widget* widget = panel->widget;
        const Area area = where == "right" ? Area::Right : where == "window" ? Area::Floating : Area::Bottom;
        Glib::signal_idle().connect_once([this, widget, area] { move(*widget, area); });
    });
    actions_->add_action_with_parameter("close", Glib::VARIANT_TYPE_STRING, [this](const Glib::VariantBase& v) {
        const std::string id = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::ustring>>(v).get();
        // Defer, like "move": the menu that triggered this lives in the tab being closed.
        Glib::signal_idle().connect_once([this, id] {
            if (Panel* panel = find(id); panel && !panel->closed) close(*panel, true);
        });
    });
    main_.insert_action_group("dock", actions_);
    setupNotebook(bottom_);
    setupNotebook(right_);
    // A click on a tab of the closed-down bottom dock opens it, whether or not the tab changes. Not
    // a click on the selected tab's ⋮ (its menu opens) or the chevron (which opens it by itself).
    auto press = Gtk::GestureClick::create();
    press->set_button(GDK_BUTTON_PRIMARY);
    press->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    press->signal_pressed().connect([this](int, double x, double y) {
        if (!bottomCollapsed_) return;
        for (Gtk::Widget* w = bottom_.pick(x, y); w && w != &bottom_; w = w->get_parent()) {
            if (w == bottomToggle_) return;
            for (const auto& p : panels_) {
                if (w == p.tabMenu) return;
                if (p.tab && (w == p.tab || w == p.tab->get_parent())) { // our label, or GtkNotebook's tab around it
                    setBottomCollapsed(false);
                    return;
                }
            }
        }
    });
    bottom_.add_controller(press);
    updateVisibility();
}

DockManager::~DockManager() {
    shuttingDown_ = true;
    saveTimer_.disconnect();
    fitIdle_.disconnect();
    g_signal_handler_disconnect(pointerWatch_, pointerWatchHandler_);
    g_object_unref(pointerWatch_);
    // Empty the floating windows before deleting them: their panels belong to the main window.
    for (auto& f : floating_) {
        while (f.notebook->get_n_pages() > 0) f.notebook->remove_page(0);
        delete f.window;
    }
    floating_.clear();
    for (auto& p : panels_)
        if (p.closed) g_object_unref(p.widget->gobj());
}

void DockManager::close(Panel& panel, bool byUser) {
    Gtk::Notebook* from = notebookOf(*panel.widget);
    panel.lastArea = from ? areaOf(from) : panel.lastArea;
    panel.closed = true;
    // Our reference keeps the panel alive outside any dock (some panels are managed widgets).
    g_object_ref(panel.widget->gobj());
    if (from) from->remove_page(*panel.widget);
    panel.tab = nullptr; // its tab went with the page
    panel.tabText = nullptr;
    panel.tabMenu = nullptr;
    saveLayoutSoon();
    closedChanged_.emit(panel.id, true, byUser);
}

void DockManager::reopen(Panel& panel, bool byUser) {
    panel.closed = false;
    Gtk::Notebook* to = panel.lastArea == Area::Bottom  ? &bottom_
                        : panel.lastArea == Area::Right ? &right_
                                                        : newFloatingWindow(panel.title);
    attach(panel, *to);
    g_object_unref(panel.widget->gobj());
    // Back where the panels' order puts it, not at the end: a project that opens brings Compiler,
    // Compile Log and Run back in front of the Terminal that stayed.
    auto placeOf = [this](Gtk::Widget* page) {
        for (size_t i = 0; i < panels_.size(); ++i)
            if (panels_[i].widget == page) return static_cast<int>(i);
        return static_cast<int>(panels_.size());
    };
    std::vector<int> open;
    for (int i = 0; i < to->get_n_pages(); ++i)
        if (Gtk::Widget* page = to->get_nth_page(i); page != panel.widget) open.push_back(placeOf(page));
    to->reorder_child(*panel.widget, dock::reopenPosition(open, placeOf(panel.widget)));
    fitTabsSoon();
    closedChanged_.emit(panel.id, false, byUser);
}

void DockManager::setClosed(const std::string& id, bool closed) {
    Panel* panel = find(id);
    if (!panel || panel->closed == closed) return;
    if (closed) close(*panel, false);
    else reopen(*panel, false);
}

bool DockManager::closed(const std::string& id) const {
    for (const auto& p : panels_)
        if (p.id == id) return p.closed;
    return false;
}

std::vector<std::pair<std::string, Glib::ustring>> DockManager::panels() const {
    std::vector<std::pair<std::string, Glib::ustring>> out;
    for (const auto& p : panels_)
        if (p.remembered) out.emplace_back(p.id, p.title);
    return out;
}

DockManager::Panel* DockManager::find(Gtk::Widget& widget) {
    for (auto& p : panels_)
        if (p.widget == &widget) return &p;
    return nullptr;
}

DockManager::Panel* DockManager::find(const std::string& id) {
    for (auto& p : panels_)
        if (p.id == id) return &p;
    return nullptr;
}

DockManager::Panel* DockManager::panelOf(const Glib::ValueBase& value) {
    if (!G_VALUE_HOLDS(value.gobj(), GTK_TYPE_WIDGET)) return nullptr;
    const auto* widget = static_cast<GtkWidget*>(g_value_get_object(value.gobj()));
    for (auto& p : panels_)
        if (p.widget->gobj() == widget) return &p;
    return nullptr;
}

bool DockManager::isDock(const Gtk::Notebook* notebook) const {
    if (notebook == &bottom_ || notebook == &right_) return true;
    return std::any_of(floating_.begin(), floating_.end(), [notebook](const Floating& f) { return f.notebook == notebook; });
}

Gtk::Notebook* DockManager::notebookOf(Gtk::Widget& widget) {
    if (bottom_.page_num(widget) >= 0) return &bottom_;
    if (right_.page_num(widget) >= 0) return &right_;
    for (auto& f : floating_)
        if (f.notebook->page_num(widget) >= 0) return f.notebook;
    return nullptr;
}

DockManager::Area DockManager::areaOf(const Gtk::Notebook* notebook) const {
    if (notebook == &bottom_) return Area::Bottom;
    if (notebook == &right_) return Area::Right;
    return Area::Floating;
}

void DockManager::setupNotebook(Gtk::Notebook& notebook) {
    notebook.set_scrollable(true); // only once even the tabs' icons don't fit (fitTabs)
    notebook.add_css_class("kevc-dock");
    // A panel tab dropped anywhere on a dock (its tabs or its panel) goes into it.
    auto target = Gtk::DropTarget::create(GTK_TYPE_WIDGET, Gdk::DragAction::MOVE);
    target->signal_drop().connect(
        [this, nb = &notebook](const Glib::ValueBase& value, double x, double y) {
            Panel* panel = panelOf(value);
            if (!panel) return false;
            Gtk::Widget* widget = panel->widget;
            const int position = dropPosition(*nb, x, y);
            // Let the drag finish before its source tab moves.
            Glib::signal_idle().connect_once([this, widget, nb, position] {
                if (isDock(nb)) moveTo(*widget, *nb, position);
            });
            // GtkNotebook switches to a tab a drag rests on for 500 ms, even after the drop; select
            // the dropped panel again once that can no longer happen.
            // (Selecting, not show(): a tab dropped on the closed-down bottom dock leaves it closed.)
            Glib::signal_timeout().connect_once(sigc::track_obj([this, widget] { select(*widget); }, *this), 600);
            return true;
        },
        false);
    notebook.add_controller(target);
    // The selected tab has the menu button and keeps its name first.
    notebook.signal_switch_page().connect([this, nb = &notebook](Gtk::Widget*, guint page) {
        if (shuttingDown_) return;
        fitTabs(*nb, static_cast<int>(page));
        fitTabsSoon();
    });
    auto changed = [this, nb = &notebook](Gtk::Widget*, guint) {
        if (shuttingDown_) return;
        updateVisibility();
        saveLayoutSoon();
        fitTabsSoon();
        // A floating window whose last panel was dragged or moved away closes itself.
        if (nb->get_n_pages() == 0) {
            for (auto& f : floating_)
                if (f.notebook == nb) {
                    Gtk::Window* w = f.window;
                    Glib::signal_idle().connect_once([this, w] { closeFloating(w, false); });
                }
        }
    };
    notebook.signal_page_added().connect(changed);
    notebook.signal_page_removed().connect(changed);
}

Gtk::Widget& DockManager::makeTabLabel(Panel& panel) {
    auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 2);
    Gtk::Widget* name = makeIconLabel(panel.icon, panel.title);
    panel.tab = box;
    panel.tabText = dynamic_cast<Gtk::Label*>(name->get_last_child());
    box->append(*name);

    auto menu = Gio::Menu::create();
    auto item = [&](const char* label, const char* where) {
        auto i = Gio::MenuItem::create(label, "");
        i->set_action_and_target("dock.move", Glib::Variant<Glib::ustring>::create(panel.id + ":" + where));
        menu->append_item(i);
    };
    item("Dock at Bottom", "bottom");
    item("Dock on Right", "right");
    item("Open in Separate Window", "window");
    auto closeSection = Gio::Menu::create();
    auto closeItem = Gio::MenuItem::create("Close Panel", "");
    closeItem->set_action_and_target("dock.close", Glib::Variant<Glib::ustring>::create(panel.id));
    closeSection->append_item(closeItem);
    menu->append_section(closeSection);
    auto* button = Gtk::make_managed<Gtk::MenuButton>();
    button->set_icon_name("view-more-symbolic");
    button->set_has_frame(false);
    button->set_menu_model(menu);
    button->set_tooltip_text("Move or close this panel (or drag the tab)");
    button->add_css_class("kevc-tab-menu");
    button->set_visible(false); // fitTabs() shows the selected tab's
    box->append(*button);
    panel.tabMenu = button;
    // A right-click on any tab opens its menu: the tab is selected first, which shows the button
    // the menu hangs from.
    Gtk::Widget* page = panel.widget;
    auto rightClick = Gtk::GestureClick::create();
    rightClick->set_button(GDK_BUTTON_SECONDARY);
    rightClick->signal_pressed().connect([this, page](int, double, double) {
        select(*page);
        Glib::signal_idle().connect_once(sigc::track_obj(
            [this, page] {
                if (Panel* p = find(*page); p && p->tabMenu && p->tabMenu->get_visible()) p->tabMenu->popup();
            },
            *this));
    });
    box->add_controller(rightClick);

    // Tabs are dragged with our own drag source rather than GtkNotebook's detachable tabs. Those
    // offer the tab to every program on the desktop, and GTK 4.14 crashes when one of them reads it
    // during the drag before the tab is dropped on another notebook (Cinnamon's desktop does). This
    // drag carries the panel widget, which only Kev-C++ can take.
    auto source = Gtk::DragSource::create();
    source->set_actions(Gdk::DragAction::MOVE);
    Gtk::Widget* widget = panel.widget;
    auto hotspot = std::make_shared<std::pair<double, double>>(0.0, 0.0);
    source->signal_prepare().connect(
        [widget, hotspot](double x, double y) {
            *hotspot = {x, y};
            GValue value = G_VALUE_INIT;
            g_value_init(&value, GTK_TYPE_WIDGET);
            g_value_set_object(&value, widget->gobj());
            auto content = Glib::wrap(gdk_content_provider_new_for_value(&value));
            g_value_unset(&value);
            return content;
        },
        false);
    Gtk::DragSource* src = source.get(); // not the RefPtr: the controller would keep itself alive
    source->signal_drag_begin().connect([src, box, hotspot](const Glib::RefPtr<Gdk::Drag>&) {
        src->set_icon(Gtk::WidgetPaintable::create(*box), static_cast<int>(hotspot->first),
                      static_cast<int>(hotspot->second));
    });
    // Dropped outside every Kev-C++ window: give the panel a window of its own.
    source->signal_drag_cancel().connect(
        [this, widget](const Glib::RefPtr<Gdk::Drag>&, Gdk::DragCancelReason reason) {
            if (reason != Gdk::DragCancelReason::NO_TARGET) return false;
            Glib::signal_idle().connect_once([this, widget] { move(*widget, Area::Floating); });
            return true;
        },
        false);
    box->add_controller(source);
    return *box;
}

void DockManager::attach(Panel& panel, Gtk::Notebook& notebook) {
    notebook.append_page(*panel.widget, makeTabLabel(panel));
}

void DockManager::setTitle(const std::string& id, const Glib::ustring& title) {
    Panel* panel = find(id);
    if (!panel || panel->title == title) return;
    panel->title = title;
    if (panel->closed || !panel->tabText) return;
    panel->tabText->set_text(title);
    fitTabsSoon();
}

bool DockManager::fitTabs(Gtk::Notebook& notebook, int current, int width) {
    if (current < 0) current = notebook.get_current_page();
    if (width < 0) width = notebook.get_width();
    std::vector<Panel*> tabs;
    for (int i = 0; i < notebook.get_n_pages(); ++i) {
        Panel* panel = find(*notebook.get_nth_page(i));
        if (!panel || !panel->tab || !panel->tabText || !panel->tabMenu) return false;
        tabs.push_back(panel);
    }
    const int count = static_cast<int>(tabs.size());
    bool changed = false;
    // One menu button in the row, on the selected tab, instead of one on every tab.
    for (int i = 0; i < count; ++i) {
        changed = changed || tabs[i]->tabMenu->get_visible() != (i == current);
        tabs[i]->tabMenu->set_visible(i == current);
    }

    // The sizes around a tab's icon and name, from tabs that are laid out. A tab added just now has
    // no size yet: the last measurements (or the first guesses) stand in until the look from idle.
    // In a row that scrolls, tabs out of view aren't mapped and the first one sits after an arrow,
    // so the row's margin is only read when every tab is in view.
    const bool allInView = std::all_of(tabs.begin(), tabs.end(), [](Panel* p) {
        return p->tab->get_parent() && p->tab->get_parent()->get_mapped() && p->tab->get_parent()->get_child_visible();
    });
    double x = 0, tabWidth = 0, nextX = 0, nextWidth = 0;
    for (int i = 0; i < count; ++i) {
        Gtk::Widget* tab = tabs[i]->tab->get_parent(); // GtkNotebook's own tab, around our label
        if (!tab || tabs[i]->tab->get_width() <= 0 || !boundsIn(*tab, notebook, x, tabWidth)) continue;
        tabChrome_ = static_cast<int>(std::lround(tabWidth)) - tabs[i]->tab->get_width();
        if (i == 0 && allInView) tabInset_ = std::max(0, static_cast<int>(std::lround(x)));
        Gtk::Widget* next = i + 1 < count ? tabs[i + 1]->tab->get_parent() : nullptr;
        if (next && boundsIn(*next, notebook, nextX, nextWidth))
            tabGap_ = std::max(0, static_cast<int>(std::lround(nextX - (x + tabWidth))));
        if (i == current && tabs[i]->tabMenu->get_width() > 0) tabMenuWidth_ = tabs[i]->tabMenu->get_width();
    }
    if (width <= 0) return changed; // not laid out yet: widthChanged() comes when it is
    // The row ends where a button at its end begins (the bottom dock's X or chevron).
    if (Gtk::Widget* end = notebook.get_action_widget(Gtk::PackType::END); end && end->get_visible()) {
        int minimum = 0, natural = 0, baseline = 0;
        end->measure(Gtk::Orientation::HORIZONTAL, -1, minimum, natural, baseline, baseline);
        width -= natural;
    }

    constexpr int kIcon = 16, kNameSpacing = 5, kMenuSpacing = 2; // makeIconLabel's, and makeTabLabel's box
    std::vector<dock::TabWidth> widths;
    for (int i = 0; i < count; ++i) {
        int text = 0, height = 0;
        tabs[i]->tabText->create_pango_layout(tabs[i]->tabText->get_text())->get_pixel_size(text, height);
        const int menu = i == current ? kMenuSpacing + tabMenuWidth_ : 0;
        widths.push_back({tabChrome_ + tabGap_ + kIcon + menu, kNameSpacing + text});
    }
    // Each tab was counted with the space after it; the last one has none.
    const std::vector<bool> named = dock::namedTabs(widths, current, width - 2 * tabInset_ + tabGap_);
    for (int i = 0; i < count; ++i) {
        changed = changed || tabs[i]->tabText->get_visible() != named[i];
        tabs[i]->tabText->set_visible(named[i]);
        // A tab that's only an icon says what it is when pointed at.
        tabs[i]->tab->set_tooltip_text(named[i] ? Glib::ustring() : tabs[i]->title);
    }
    return changed;
}

bool DockManager::fitAllTabs() {
    bool changed = fitTabs(bottom_);
    changed = fitTabs(right_) || changed;
    for (auto& f : floating_) changed = fitTabs(*f.notebook) || changed;
    return changed;
}

void DockManager::fitTabsFromIdle(int rounds) {
    if (shuttingDown_ || fitIdle_.connected()) return;
    fitIdle_ = Glib::signal_idle().connect(sigc::track_obj(
        [this, rounds] {
            fitIdle_.disconnect();
            // A change moves the tabs, and what's measured on them may differ once they're laid out
            // again (a row that scrolled no longer does): look again, a few times at most.
            if (!shuttingDown_ && fitAllTabs() && rounds > 1) fitTabsFromIdle(rounds - 1);
            return false;
        },
        *this));
}

void DockManager::fitTabsSoon() {
    if (shuttingDown_) return;
    fitAllTabs();
    fitTabsFromIdle(3);
}

void DockManager::widthChanged(int bottomWidth) {
    if (shuttingDown_) return;
    // At once for the bottom dock when its new width is known: the window lays out again before it's
    // drawn, so a narrower row never shows its scroll arrows for a frame. The other docks get their
    // widths after this call; the look from idle is theirs.
    if (bottomWidth > 0) fitTabs(bottom_, -1, bottomWidth);
    fitTabsFromIdle(3);
}

void DockManager::sizeBottom() {
    if (shuttingDown_ || bottomPaned_.get_height() <= 0 || !bottom_.get_visible()) return;
    // A height the user chose is set once; the paned keeps it from then on (its end child doesn't
    // resize with the window). Until they choose, the dock follows the window at 30%.
    if (!bottomCollapsed_ && bottomChosen_ > 0 && bottomPlaced_) return;
    placeBottom();
}

void DockManager::placeBottom() {
    const int column = bottomPaned_.get_height();
    if (shuttingDown_ || column <= 0 || !bottom_.get_visible()) return;
    // Closed down, the handle goes as low as it can: max-position, where the dock keeps its least
    // height, the row of tabs. That moves with the window and is only recomputed once the hidden
    // pages have been laid out; each change brings us back here. (A position beyond it isn't
    // clamped: GTK 4.14 then lays the dock out below the window's edge.)
    const int max = bottomPaned_.property_max_position().get_value();
    const int position = bottomCollapsed_ ? max : column - dock::bottomHeight(column, bottomChosen_);
    if (!bottomCollapsed_) bottomPlaced_ = bottomChosen_ > 0;
    if (position == bottomPaned_.get_position()) return;
    settingBottom_ = true;
    bottomPaned_.set_position(position);
    settingBottom_ = false;
}

void DockManager::setBottomCollapsed(bool collapsed) {
    if (collapsed == bottomCollapsed_ || shuttingDown_) return;
    bottomCollapsed_ = collapsed;
    applyBottomCollapsed();
    placeBottom();
    saveLayoutSoon();
    bottomCollapsedChanged_.emit(collapsed);
}

void DockManager::applyBottomCollapsed() {
    if (bottomPages_) bottomPages_->set_visible(!bottomCollapsed_);
    // The design's least height is room for a panel; closed down, the tabs need only their own.
    bottom_.set_size_request(-1, bottomCollapsed_ ? -1 : bottomMinHeight_);
    if (!bottomToggle_) return;
    bottomToggle_->set_icon_name(bottomCollapsed_ ? "kevc-chevron-up-symbolic" : "window-close-symbolic");
    bottomToggle_->set_tooltip_text(bottomCollapsed_ ? "Open the bottom panel" : "Close the bottom panel (its tabs stay)");
}

void DockManager::add(const std::string& id, const Glib::ustring& title, Gtk::Widget& widget, const char* icon,
                      bool remembered) {
    panels_.push_back({id, title, &widget, icon});
    panels_.back().remembered = remembered;
    attach(panels_.back(), bottom_);
}

void DockManager::move(Gtk::Widget& widget, Area area) {
    Panel* panel = find(widget);
    if (!panel) return;
    if (panel->closed) {
        panel->lastArea = area; // where it comes back when reopened
        return;
    }
    Gtk::Notebook* from = notebookOf(widget);
    if (from && areaOf(from) == area && area != Area::Floating) {
        show(widget);
        return;
    }
    if (from && area == Area::Floating && from->get_n_pages() == 1 && areaOf(from) == Area::Floating) {
        show(widget); // already alone in its own window
        return;
    }
    Gtk::Notebook* to = area == Area::Bottom ? &bottom_ : area == Area::Right ? &right_ : newFloatingWindow(panel->title);
    // Keep the panel alive while it has no parent (some panels are managed widgets).
    g_object_ref(widget.gobj());
    if (from) from->remove_page(widget);
    attach(*panel, *to);
    g_object_unref(widget.gobj());
    show(widget);
}

void DockManager::moveTo(Gtk::Widget& widget, Gtk::Notebook& to, int position) {
    Panel* panel = find(widget);
    if (!panel) return;
    Gtk::Notebook* from = notebookOf(widget);
    if (from == &to) {
        // Dropped on its own dock: a reorder. Tabs after it move left once it's taken out.
        const int current = to.page_num(widget);
        if (position < 0) position = to.get_n_pages() - 1;
        else if (position > current) --position;
        to.reorder_child(widget, position);
        select(widget);
        return;
    }
    g_object_ref(widget.gobj()); // keep it alive while it has no parent (some panels are managed)
    if (from) from->remove_page(widget);
    attach(*panel, to);
    if (position >= 0) to.reorder_child(widget, position);
    g_object_unref(widget.gobj());
    select(widget);
}

int DockManager::dropPosition(Gtk::Notebook& notebook, double x, double y) {
    for (int i = 0; i < notebook.get_n_pages(); ++i) {
        Gtk::Widget* tab = notebook.get_tab_label(*notebook.get_nth_page(i));
        graphene_rect_t r;
        if (!tab || !gtk_widget_compute_bounds(tab->gobj(), GTK_WIDGET(notebook.gobj()), &r)) continue;
        // Only drops on the tab row pick a place; a drop on the panel itself appends.
        const double top = r.origin.y - 8, bottom = r.origin.y + r.size.height + 8;
        if (y < top || y > bottom) return -1;
        if (x < r.origin.x + r.size.width / 2) return i;
    }
    return -1;
}

void DockManager::show(Gtk::Widget& widget) {
    if (Panel* panel = find(widget); panel && panel->closed) reopen(*panel, false);
    Gtk::Notebook* nb = notebookOf(widget);
    if (!nb) return;
    nb->set_visible(true);
    nb->set_current_page(nb->page_num(widget));
    if (nb == &bottom_) setBottomCollapsed(false);
    if (areaOf(nb) == Area::Floating)
        if (auto* window = dynamic_cast<Gtk::Window*>(nb->get_root())) window->present();
}

void DockManager::select(Gtk::Widget& widget) {
    if (Gtk::Notebook* nb = notebookOf(widget)) nb->set_current_page(nb->page_num(widget));
}

Gtk::Notebook* DockManager::newFloatingWindow(const Glib::ustring& title) {
    auto* window = new Gtk::Window();
    window->set_title(title + " — Kev-C++");
    window->set_default_size(760, 420);
    window->set_transient_for(main_);
    // Same keyboard shortcuts as the main window (F9, F10, F5, ...) and the panel menus.
    if (auto app = main_.get_application()) app->add_window(*window);
    window->insert_action_group("win", Glib::wrap(G_ACTION_GROUP(main_.gobj()), true));
    window->insert_action_group("dock", actions_);

    auto* notebook = Gtk::make_managed<Gtk::Notebook>();
    setupNotebook(*notebook);
    notebook->signal_switch_page().connect([this, window](Gtk::Widget* page, guint) {
        if (Panel* p = page ? find(*page) : nullptr) window->set_title(p->title + " — Kev-C++");
    });
    window->set_child(*notebook);
    // Closing a panel window docks its panels back at the bottom rather than losing them.
    window->signal_close_request().connect(
        [this, window] {
            closeFloating(window, true);
            return true;
        },
        false);
    floating_.push_back({window, notebook});
    window->present();
    return notebook;
}

void DockManager::closeFloating(Gtk::Window* window, bool redock) {
    auto it = std::find_if(floating_.begin(), floating_.end(), [window](const Floating& f) { return f.window == window; });
    if (it == floating_.end()) return;
    Gtk::Notebook* nb = it->notebook;
    if (redock) {
        std::vector<Gtk::Widget*> pages;
        for (int i = 0; i < nb->get_n_pages(); ++i) pages.push_back(nb->get_nth_page(i));
        for (Gtk::Widget* page : pages) move(*page, Area::Bottom);
    }
    if (nb->get_n_pages() > 0) return; // something we don't manage is still in there
    floating_.erase(it);
    window->set_visible(false);
    Glib::signal_idle().connect_once([window] { delete window; });
    saveLayoutSoon();
}

void DockManager::acceptFloatingDrops(Gtk::Widget& area) {
    // A panel tab dropped on the window but not on a dock (e.g. on the editor) gets its own window.
    auto target = Gtk::DropTarget::create(GTK_TYPE_WIDGET, Gdk::DragAction::MOVE);
    target->signal_drop().connect(
        [this](const Glib::ValueBase& value, double, double) {
            Panel* panel = panelOf(value);
            if (!panel) return false;
            Gtk::Widget* widget = panel->widget;
            // Let the drag finish before its source tab moves.
            Glib::signal_idle().connect_once([this, widget] { move(*widget, Area::Floating); });
            return true;
        },
        false);
    area.add_controller(target);
}

void DockManager::updateVisibility() {
    bottom_.set_visible(bottom_.get_n_pages() > 0);
    const bool showRight = right_.get_n_pages() > 0;
    right_.set_visible(showRight);
    if (showRight && !rightSized_) {
        rightSized_ = true;
        const int width = rightPaned_.get_width();
        rightPaned_.set_position(width > kRightDockWidth * 2 ? width - kRightDockWidth : 820);
    }
    if (!showRight) rightSized_ = false;
}

void DockManager::resetLayout() {
    bottomChosen_ = 0; // back to 30% of the column, open
    bottomPlaced_ = false;
    setBottomCollapsed(false);
    sizeBottom();
    saveLayoutSoon();
    for (auto& p : panels_) move(*p.widget, Area::Bottom);
    // Restore the original tab order (closed panels stay closed, but come back at the bottom).
    int position = 0;
    for (auto& p : panels_)
        if (!p.closed) bottom_.reorder_child(*p.widget, position++);
    if (!panels_.empty()) bottom_.set_current_page(0);
}

void DockManager::saveLayoutSoon() {
    if (!restored_ || restoring_ || shuttingDown_) return;
    saveTimer_.disconnect();
    saveTimer_ = Glib::signal_timeout().connect(
        [this] {
            saveLayout();
            return false;
        },
        400);
}

void DockManager::saveLayout() {
    nlohmann::json panels = nlohmann::json::object();
    for (auto& p : panels_) {
        if (!p.remembered) continue;
        if (p.closed) panels[p.id] = areaName(p.lastArea);
        else if (Gtk::Notebook* nb = notebookOf(*p.widget)) panels[p.id] = areaName(areaOf(nb));
    }
    std::error_code ec;
    fs::create_directories(layoutFile().parent_path(), ec);
    nlohmann::json layout{{"version", 1}, {"panels", panels}};
    if (bottomChosen_ > 0) layout["bottomHeight"] = bottomChosen_;
    if (bottomCollapsed_) layout["bottomCollapsed"] = true;
    std::ofstream(layoutFile()) << layout.dump(2) << "\n";
}

void DockManager::restoreLayout() {
    restored_ = true;
    const nlohmann::json layout = readLayout();
    restoring_ = true;
    const nlohmann::json panels = layout.value("panels", nlohmann::json::object()); // keep alive while iterating
    for (auto& [id, where] : panels.items()) {
        Panel* p = find(id);
        if (!p || !where.is_string()) continue;
        const std::string w = where.get<std::string>();
        if (w == "right") move(*p->widget, Area::Right);
        else if (w == "window") move(*p->widget, Area::Floating);
    }
    restoring_ = false;
    if (!panels_.empty() && bottom_.get_n_pages() > 0) bottom_.set_current_page(0);
}

} // namespace kevc
