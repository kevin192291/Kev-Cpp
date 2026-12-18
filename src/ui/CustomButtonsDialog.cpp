#include "ui/CustomButtonsDialog.h"

#include "ui/Dialogs.h"

namespace kevc {

CustomButtonsDialog::CustomButtonsDialog(BaseObjectType* object, const Glib::RefPtr<Gtk::Builder>& builder,
                                         Gtk::Window& parent, const std::vector<CustomButton>& buttons,
                                         const std::string& where, SaveHandler onSave)
    : CustomButtonsDialogUi(object, builder),
      rows_{{{text1_, command1_, onToolbar1_, showOutput1_},
             {text2_, command2_, onToolbar2_, showOutput2_},
             {text3_, command3_, onToolbar3_, showOutput3_},
             {text4_, command4_, onToolbar4_, showOutput4_},
             {text5_, command5_, onToolbar5_, showOutput5_}}},
      onSave_(std::move(onSave)) {
    set_transient_for(parent);
    for (size_t i = 0; i < rows_.size() && i < buttons.size(); ++i) {
        const Row& row = rows_[i];
        row.text->set_text(buttons[i].text);
        row.command->set_text(buttons[i].command);
        row.onToolbar->set_active(buttons[i].onToolbar);
        row.showOutput->set_active(buttons[i].showOutput);
    }
    where_->set_text(where);
    closeOnEscape(*this);
    deleteWhenHidden(this);
    // The first row without a button, ready for a new one (the first row when all five are used).
    const size_t next = std::min(buttons.size(), rows_.size() - 1);
    rows_[next].text->grab_focus();
}

void CustomButtonsDialog::on_cancel_clicked() {
    close();
}

void CustomButtonsDialog::on_save_clicked() {
    std::vector<CustomButton> rows;
    for (const Row& row : rows_)
        rows.push_back({row.text->get_text(), row.command->get_text(), row.onToolbar->get_active(),
                        row.showOutput->get_active()});
    const custom::Rows result = custom::fromRows(rows);
    if (!result.error.empty()) {
        error_->set_text(result.error);
        error_->set_visible(true);
        return;
    }
    if (onSave_) onSave_(result.buttons);
    close();
}

} // namespace kevc
