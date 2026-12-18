#pragma once

#include "ui/CustomButtonsDialog.ui.h"

#include "core/CustomButtons.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace kevc {

// Tools → Custom Buttons: the open project's own toolbar buttons, up to five, each a text and a
// command line. Its layout is CustomButtonsDialog.ui (edit it on Kev-C++'s Design page); this class
// fills the rows from the project's buttons and hands the edited ones to `onSave`. It deletes itself
// when closed.
class CustomButtonsDialog : public CustomButtonsDialogUi {
public:
    using SaveHandler = std::function<void(std::vector<CustomButton>)>;

    // `where` says where the buttons are kept (the project's .kevc, or only this computer).
    static CustomButtonsDialog* create(Gtk::Window& parent, const std::vector<CustomButton>& buttons,
                                       const std::string& where, SaveHandler onSave) {
        return CustomButtonsDialogUi::create<CustomButtonsDialog>(parent, buttons, where, std::move(onSave));
    }
    CustomButtonsDialog(BaseObjectType* object, const Glib::RefPtr<Gtk::Builder>& builder, Gtk::Window& parent,
                        const std::vector<CustomButton>& buttons, const std::string& where, SaveHandler onSave);

protected:
    void on_cancel_clicked() override;
    void on_save_clicked() override;

private:
    struct Row {
        Gtk::Entry* text;
        Gtk::Entry* command;
        Gtk::CheckButton* onToolbar;
        Gtk::CheckButton* showOutput;
    };

    std::array<Row, custom::kMaxButtons> rows_;
    SaveHandler onSave_;
};

} // namespace kevc
