#include "./shout.h"
#include "editor/subsystems/game_localized_strings/core.h"

FormDialogShout::FormDialogShout(dovah::form_stub& stub, QWidget* parent) : QDialog(parent) {
   initialize(stub);

   this->ui.word0->linkToForm(0, &stub);
   this->ui.word1->linkToForm(1, &stub);
   this->ui.word2->linkToForm(2, &stub);
   //
   this->ui.menuDisplayObject->setAllowedFormType(dovah::form_type::statik);
   this->ui.menuDisplayObject->setAllowNone(true);
   
   this->load();
}
void FormDialogShout::_load_impl() {
   auto& gls = dovahkit::subsystems::game_localized_strings::core::get();
   
   this->ui.editorID->setText(QString::fromStdString(this->stub->get_editor_id()));
   this->ui.name->setText(gls.convert_localized_string(this->form->name));
   this->ui.treatAsPower->setChecked(this->test_record_flags(loaded_form_type::form_flag::treat_as_power));
   this->ui.menuDisplayObject->setFormStub(this->form->menu_display_object.get_form_stub());
   this->ui.description->setPlainText(this->form->description.c_str());
   this->ui.word0->load();
   this->ui.word1->load();
   this->ui.word2->load();
}
void FormDialogShout::_save_impl() {
   auto& gls = dovahkit::subsystems::game_localized_strings::core::get();
   
   this->stub->editorID = this->ui.editorID->text().toStdString();
   gls.assign_localized_string(this->form->name, this->ui.name->text());
   this->edit_record_flags(loaded_form_type::form_flag::treat_as_power, this->ui.treatAsPower->isChecked());
   this->write_form_ref(this->form->menu_display_object, this->ui.menuDisplayObject->formStub());
   this->form->description = this->ui.description->toPlainText().toStdString();
   this->ui.word0->save();
   this->ui.word1->save();
   this->ui.word2->save();
}