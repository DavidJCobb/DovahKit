#include "./QuestDialogueTabBody.h"
#include <cassert>
#include <QInputDialog>
#include <QMessageBox>
#include "dovah/data/dialogue/topic_subtype.h"
#include "dovah/form_stubs/helpers/can_ever_be_edited.h"
#include "dovah/form_stubs/helpers/get_dialogue_topic_branch.h"
#include "dovah/forms/DialogueBranch.h"
#include "dovah/forms/Topic.h"
#include "dovah/forms/TopicInfo.h"
#include "dovah/load_order_requests/form_creation_request.h"
#include "editor/core.h"
#include "editor/form_stub_meta_type.h"
#include "editor/open_window_for_form.h"
#include "ui/utils/set_custom_context_menu.h"
#include "ui/utils/set_tableview_column_flex.h"
#include "ui/utils/set_tableview_column_widths.h"
#include "ui/utils/typical_tableview_config.h"

#include "./QuestDialogueBranchesModel.h"
#include "./QuestDialogueBranchedTopicsModel.h"
#include "./QuestDialogueBranchlessTopicsModel.h"
#include "./QuestDialogueTopicInfosModel.h"

#include <QDialog>
#include <QGridLayout>
#include <QListWidget>
#include <QPushButton>
namespace {
   static uint32_t _pick_subtype(QuestAllDialogueDatastore* ds, dovah::dialogue::category cat, QWidget* parent) {
      QDialog*     dialog = new QDialog(parent);
      QListWidget* list   = new QListWidget(dialog);
      {
         dialog->setWindowTitle(QuestDialogueTabBody::tr("Pick topic type"));
         auto* layout = new QGridLayout(dialog);
         layout->addWidget(list);

         auto* btn = new QHBoxLayout(dialog);
         layout->addLayout(btn, 1, 0);

         btn->addStretch(1);
         {
            auto* button = new QPushButton(QuestDialogueTabBody::tr("OK"), dialog);
            btn->addWidget(button);
            QObject::connect(button, &QPushButton::clicked, dialog, &QDialog::accept);
         }
         {
            auto* button = new QPushButton(QuestDialogueTabBody::tr("Cancel"), dialog);
            btn->addWidget(button);
            QObject::connect(button, &QPushButton::clicked, dialog, &QDialog::reject);
         }
         btn->addStretch(1);
      }

      bool any_subtypes_available = false;
      {
         auto subtypes = ds->get_available_branchless_topic_subtypes(cat);
         any_subtypes_available = !subtypes.empty();

         for (auto* dfn : subtypes) {
            QString name = QString::fromStdString(std::string(dfn->internal_name));

            auto* item = new QListWidgetItem(name);
            item->setData(Qt::UserRole, dfn->signature);
            list->addItem(item);
            any_subtypes_available = true;
         }
      }
      if (!any_subtypes_available) {
         dialog->deleteLater();
         QMessageBox::critical(
            parent,
            QuestDialogueTabBody::tr("Error"),
            QuestDialogueTabBody::tr("All possible dialogue types have been used.")
         );
         return 0;
      }
      {
         auto result = dialog->exec();
         if (result == QDialog::Rejected)
            return 0;
      }
      dialog->deleteLater();

      uint32_t subtype = 0;
      {
         auto row = list->currentRow();
         if (row >= 0)
            if (auto* item = list->item(row))
               subtype = item->data(Qt::UserRole).toInt();
      }
      return subtype;
   }
}

#include "dovah/exceptions/form_creation_failed.h"
#include "editor/localize/form_creation_error_code.h"
namespace {
   static void _report_form_create_error(QWidget* window, const dovah::exceptions::form_creation_failed::error_code ec) {
      QString text = editor::localize::form_creation_error_code(ec);
      bool    should_be_impossible = false;
      switch (ec) {
         using enum dovah::exceptions::form_creation_failed::error_code;
         case invalid_form_type:
         case unimplemented_form_type:
         case invalid_parent_child_relationship:
         case exterior_grid_coordinates_already_taken:
         case cannot_create_reference_with_no_parent_cell:
         case interior_cell_clone_cannot_have_parent:
         case exterior_cell_clone_must_have_parent:
         case form_type_unavailable_in_current_game:
            should_be_impossible = true;
            break;
      }
      if (should_be_impossible) {
         text = QuestDialogueTabBody::tr("%1 (Wait, what? How did you get the dialogue editor to try to do that?)").arg(text);
      }
      QMessageBox::critical(
         window,
         QObject::tr("Error", "create new form error"),
         QObject::tr("Unable to create new form. %1").arg(text)
      );
   }
}

static bool _can_create_branch_in(const dovah::form_stub* quest) {
   return quest && quest->formID != 0;
}
static bool _can_create_topic_in(const dovah::form_stub* quest, const dovah::form_stub* branch) {
   if (!quest || quest->formID == 0)
      return false;
   if (branch && branch->formID == 0)
      return false;
   return true;
}
static bool _can_ever_override_form(const dovah::form_stub* form) {
   if (!form)
      return false;
   return dovah::form_stub_helpers::can_ever_be_edited(*form);
}

#pragma region context_menu_definition
   void QuestDialogueTabBody::context_menu_definition::make_for(QWidget& widget, bool allow_reordering, QString transplant_label) {
      auto& menu  = this->menu;
      auto& items = this->actions;
      ui::set_custom_context_menu(widget, menu);

      items.create = menu.addAction(tr("New..."));
      items.edit   = menu.addAction(tr("Edit..."));
      if (allow_reordering) {
         items.move_up   = menu.addAction(tr("Move Up"));
         items.move_down = menu.addAction(tr("Move Down"));
      }
      if (!transplant_label.isEmpty()) {
         //
         // If you pass a label for the transplant option (e.g. "Move to other branch"), then 
         // we'll create the option. Currently, though, transplantation is not implemented.
         //
         items.transplant = menu.addAction(transplant_label);
      }
      items.remove   = menu.addAction(tr("Delete"));
      items.use_info = menu.addAction(tr("Use Info"));
   }
   void QuestDialogueTabBody::context_menu_definition::update_enable_states(bool has_datastore, bool has_item) {
      auto& items = this->actions;
      items.create->setEnabled(has_datastore);
      items.edit->setEnabled(has_item);
      if (items.move_up) {
         items.move_up->setEnabled(has_item);
         items.move_down->setEnabled(has_item);
      }
      if (items.transplant) {
         items.transplant->setEnabled(has_item);
      }
      items.remove->setEnabled(has_item);
      items.use_info->setEnabled(has_item);
   }
#pragma endregion

QuestDialogueTabBody::QuestDialogueTabBody(QWidget* parent) : QWidget(parent) {
   this->ui.setupUi(this);

   {
      auto* view  = this->ui.branches;
      auto* model = this->_models.branches = new QuestDialogueBranchesModel(this);
      view->setModel(model);
      ui::typical_tableview_config(view);
      ui::set_tableview_column_flex(view, [](DKHeaderView& header, const QFontMetrics& metrics) {
         header.setColumnFlex(QuestDialogueBranchesModel::Column::EditorID, 1, 0, 100);
         header.setColumnFlex(QuestDialogueBranchesModel::Column::FormID,   0, 0, 4);
         header.setColumnFlex(QuestDialogueBranchesModel::Column::Flags,    0, 0, metrics.boundingRect("XX").width() * 1.5F + 4);
      });

      QObject::connect(view, &QAbstractItemView::doubleClicked, this, &QuestDialogueTabBody::_branch_button_edit);

      auto* sel_model = view->selectionModel();
      QObject::connect(sel_model, &QItemSelectionModel::selectionChanged, this, &QuestDialogueTabBody::_branch_selection_changed);

      QObject::connect(this->ui.buttonBranchNew,    &QPushButton::clicked, this, &QuestDialogueTabBody::_branch_button_new);
      QObject::connect(this->ui.buttonBranchEdit,   &QPushButton::clicked, this, &QuestDialogueTabBody::_branch_button_edit);
      QObject::connect(this->ui.buttonBranchDelete, &QPushButton::clicked, this, &QuestDialogueTabBody::_branch_button_delete);

      {
         auto& cm = this->_context_menus.branches;
         cm.make_for(*view, false);
         QObject::connect(cm.actions.create,   &QAction::triggered, this, &QuestDialogueTabBody::_branch_button_new);
         QObject::connect(cm.actions.edit,     &QAction::triggered, this, &QuestDialogueTabBody::_branch_button_edit);
         QObject::connect(cm.actions.remove,   &QAction::triggered, this, &QuestDialogueTabBody::_branch_button_delete);
         QObject::connect(cm.actions.use_info, &QAction::triggered, this, [this]() {
            if (auto* stub = this->selected_branch())
               open_use_info_dialog_for_form(*stub);
         });
         QObject::connect(&cm.menu, &QMenu::aboutToShow, this, [this, &cm]() {
            auto* branch        = this->selected_branch();
            bool  has_datastore = this->datastore();
            cm.update_enable_states(has_datastore, !!branch);

            if (!_can_create_branch_in(this->_quest()))
               cm.actions.create->setEnabled(false);
            if (!_can_ever_override_form(branch))
               cm.actions.remove->setEnabled(false);
         });
      }
   }
   {
      auto* view = this->ui.topics;
      auto* model = this->_models.topics.branched = new QuestDialogueBranchedTopicsModel(this);
      view->setModel(model);
      ui::typical_tableview_config(view);
      ui::set_tableview_column_widths(view, [](QHeaderView& header, const QFontMetrics& metrics) {
         header.resizeSection(QuestDialogueBranchedTopicsModel::Column::EditorID,    100);
         header.resizeSection(QuestDialogueBranchedTopicsModel::Column::IsBranchStartingTopic, metrics.boundingRect(" < ").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueBranchedTopicsModel::Column::FormID,      4);
         header.resizeSection(QuestDialogueBranchedTopicsModel::Column::DisplayText, 100);
         //header.resizeSection(QuestDialogueBranchlessTopicsModel::Column::Subtype,   metrics.boundingRect("CombatCombat").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueBranchedTopicsModel::Column::Priority,    metrics.boundingRect("100").width() * 1.5F + 4);
      });

      QObject::connect(view, &QAbstractItemView::doubleClicked, this, &QuestDialogueTabBody::_topic_button_edit);

      // Don't forget the alternate model, too!
      this->_models.topics.branchless = new QuestDialogueBranchlessTopicsModel(this);
      
      QObject::connect(this->ui.buttonTopicNew,    &QPushButton::clicked, this, &QuestDialogueTabBody::_topic_button_new);
      QObject::connect(this->ui.buttonTopicEdit,   &QPushButton::clicked, this, &QuestDialogueTabBody::_topic_button_edit);
      QObject::connect(this->ui.buttonTopicDelete, &QPushButton::clicked, this, &QuestDialogueTabBody::_topic_button_delete);

      {
         auto& cm = this->_context_menus.topics;
         cm.make_for(*view, false);
         QObject::connect(cm.actions.create,   &QAction::triggered, this, &QuestDialogueTabBody::_topic_button_new);
         QObject::connect(cm.actions.edit,     &QAction::triggered, this, &QuestDialogueTabBody::_topic_button_edit);
         QObject::connect(cm.actions.remove,   &QAction::triggered, this, &QuestDialogueTabBody::_topic_button_delete);
         QObject::connect(cm.actions.use_info, &QAction::triggered, this, [this]() {
            if (auto* stub = this->selected_topic())
               open_use_info_dialog_for_form(*stub);
         });
         QObject::connect(&cm.menu, &QMenu::aboutToShow, this, [this, &cm]() {
            bool has_datastore = this->datastore();
            bool has_item      = this->selected_topic();
            cm.update_enable_states(has_datastore, has_item);

            auto* quest = this->_quest();
            if (!_can_create_topic_in(quest, this->selected_branch()))
               cm.actions.create->setEnabled(false);
            if (has_item && !this->_can_delete_selected_topic())
               cm.actions.remove->setEnabled(false);
         });
      }
   }
   {
      auto* view = this->ui.infos;
      auto* model = this->_models.infos = new QuestDialogueTopicInfosModel(this);
      view->setModel(model);
      ui::typical_tableview_config(view);
      ui::set_tableview_column_widths(view, [](QHeaderView& header, const QFontMetrics& metrics) {
         header.resizeSection(QuestDialogueTopicInfosModel::Column::InfoText,        200);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::EditorID,        4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::FormID,          4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::Flags,           metrics.boundingRect("EEEEEO(1.00)").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::ResponseCount,   metrics.boundingRect("10").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::Speaker,         metrics.boundingRect("Protagonist").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::Target,          metrics.boundingRect("Protagonist").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::InFaction,       metrics.boundingRect("Protagonist").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::IsVoiceType,     metrics.boundingRect("FemaleEvenToned").width() * 1.5F + 4);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::Conditions,      100);
         header.resizeSection(QuestDialogueTopicInfosModel::Column::HasResultScript, metrics.boundingRect("Y").width() * 1.5F + 4);
      });

      QObject::connect(view, &QAbstractItemView::doubleClicked, this, &QuestDialogueTabBody::_info_button_edit);

      auto* sel_model = view->selectionModel();
      QObject::connect(sel_model, &QItemSelectionModel::selectionChanged, this, &QuestDialogueTabBody::_info_selection_changed);
      
      QObject::connect(this->ui.buttonInfoNew,      &QPushButton::clicked, this, &QuestDialogueTabBody::_info_button_new);
      QObject::connect(this->ui.buttonInfoEdit,     &QPushButton::clicked, this, &QuestDialogueTabBody::_info_button_edit);
      QObject::connect(this->ui.buttonInfoMoveUp,   &QPushButton::clicked, this, &QuestDialogueTabBody::_info_button_move_up);
      QObject::connect(this->ui.buttonInfoMoveDown, &QPushButton::clicked, this, &QuestDialogueTabBody::_info_button_move_down);
      QObject::connect(this->ui.buttonInfoDelete,   &QPushButton::clicked, this, &QuestDialogueTabBody::_info_button_delete);

      {
         auto& cm = this->_context_menus.infos;
         cm.make_for(*view, true);
         QObject::connect(cm.actions.create,    &QAction::triggered, this, &QuestDialogueTabBody::_info_button_new);
         QObject::connect(cm.actions.edit,      &QAction::triggered, this, &QuestDialogueTabBody::_info_button_edit);
         QObject::connect(cm.actions.move_up,   &QAction::triggered, this, &QuestDialogueTabBody::_info_button_move_up);
         QObject::connect(cm.actions.move_down, &QAction::triggered, this, &QuestDialogueTabBody::_info_button_move_down);
         QObject::connect(cm.actions.remove,    &QAction::triggered, this, &QuestDialogueTabBody::_info_button_delete);
         QObject::connect(cm.actions.use_info,  &QAction::triggered, this, [this]() {
            if (auto* stub = this->selected_info())
               open_use_info_dialog_for_form(*stub);
         });
         QObject::connect(&cm.menu, &QMenu::aboutToShow, this, [this, &cm]() {
            auto* info          = this->selected_info();
            bool  has_datastore = this->datastore();
            cm.update_enable_states(has_datastore, !!info);

            if (!_can_ever_override_form(info))
               cm.actions.remove->setEnabled(false);
         });
      }
   }

   // Do this last, as signals triggered will try to access the other models.
   this->_set_up_topic_selection_model();
}

QuestAllDialogueDatastore* QuestDialogueTabBody::datastore() const {
   //
   // NOTE: Avoid using the "branches" model for this. We clear it when showing 
   //       branchless categories by setting its datastore to nullptr.
   //
   return this->_models.infos->datastore();
}

void QuestDialogueTabBody::setCategory(dovah::dialogue::category c) {
   if (c == this->_category)
      return;
   this->_category = c;

   if (c == dovah::dialogue::category::topic) {
      this->_models.branches->setDatastore(this->datastore());
      this->ui.branches->setEnabled(true);
      this->ui.buttonBranchNew->setEnabled(true);
      this->ui.buttonBranchEdit->setEnabled(false);
      this->ui.buttonBranchDelete->setEnabled(false);

      this->ui.topics->setModel(this->_models.topics.branched);
      if (auto* header = this->ui.topics->horizontalHeader()) {
         auto metrics = QFontMetrics(header->font());
         header->resizeSection(QuestDialogueBranchedTopicsModel::Column::IsBranchStartingTopic, metrics.boundingRect(" < ").width() * 1.5F + 4);
      }

      this->_reset_selection_of(this->ui.branches);
      this->_branch_selection_changed(); // just in case; see other situation where sel-changed funcs needed to be called manually
   } else {
      this->_models.branches->setDatastore(nullptr);
      this->ui.branches->setEnabled(false);
      this->ui.buttonBranchNew->setEnabled(false);
      this->ui.buttonBranchEdit->setEnabled(false);
      this->ui.buttonBranchDelete->setEnabled(false);

      this->ui.topics->setModel(this->_models.topics.branchless);
      this->_models.topics.branchless->setCategory(c);
      if (auto* header = this->ui.topics->horizontalHeader()) {
         auto metrics = QFontMetrics(header->font());
         header->resizeSection(QuestDialogueBranchlessTopicsModel::Column::Subtype, metrics.boundingRect("CombatCombat").width() * 1.5F + 4);
      }
   }
   this->_set_up_topic_selection_model();
}
void QuestDialogueTabBody::setDatastore(QuestAllDialogueDatastore* ds) {
   if (this->_category == dovah::dialogue::category::topic) {
      this->_models.branches->setDatastore(ds);
   }
   this->_models.topics.branched->setDatastore(ds);
   this->_models.topics.branchless->setDatastore(ds);
   this->_models.infos->setDatastore(ds);
}

void QuestDialogueTabBody::_set_up_topic_selection_model() {
   auto* sel_model = this->ui.topics->selectionModel();
   QObject::connect(sel_model, &QItemSelectionModel::selectionChanged, this, &QuestDialogueTabBody::_topic_selection_changed);
   this->_topic_selection_changed();
}

void QuestDialogueTabBody::_reset_selection_of(QTableView* view) {
   view->selectionModel()->clear();
}

void QuestDialogueTabBody::_branch_selection_changed() {
   dovah::form_stub* stub = this->selected_branch();

   bool stub_is_valid = stub != nullptr;
   bool can_delete    = stub_is_valid;
   bool can_add_topic = stub_is_valid;
   if (stub_is_valid) {
      can_delete    = dovah::form_stub_helpers::can_ever_be_edited(*stub);
      can_add_topic = _can_create_topic_in(this->_quest(), stub);
   }
   this->ui.buttonBranchEdit->setEnabled(stub_is_valid);
   this->ui.buttonBranchDelete->setEnabled(can_delete);
   this->ui.buttonTopicNew->setEnabled(can_add_topic);

   this->_models.topics.branched->setRootBranch(stub);
   _reset_selection_of(this->ui.topics);
   _topic_selection_changed(); // I guess if the underlying model gets reset it doesn't trigger a selection change?! so we gotta fire it manually. Ugh...
}
void QuestDialogueTabBody::_topic_selection_changed() {
   dovah::form_stub* stub = this->selected_topic();

   bool stub_is_valid = stub != nullptr;
   bool can_delete    = stub_is_valid;
   if (stub_is_valid) {
      can_delete = dovah::form_stub_helpers::can_ever_be_edited(*stub);
   }
   this->ui.buttonTopicEdit->setEnabled(stub_is_valid);
   this->ui.buttonTopicDelete->setEnabled(can_delete);
   this->ui.buttonInfoNew->setEnabled(stub_is_valid);
   if (stub_is_valid) {
      this->ui.buttonTopicDelete->setEnabled(this->_can_delete_selected_topic());
   } else {
      this->ui.buttonTopicDelete->setEnabled(false);
   }

   this->_models.infos->setRootTopic(stub);
   _reset_selection_of(this->ui.infos);
   _info_selection_changed(); // I guess if the underlying model gets reset it doesn't trigger a selection change?! so we gotta fire it manually. Ugh...
}
void QuestDialogueTabBody::_info_selection_changed() {
   dovah::form_stub* stub = this->selected_info();

   bool stub_is_valid = stub != nullptr;
   this->ui.buttonInfoEdit->setEnabled(stub_is_valid);
   this->ui.buttonInfoMoveUp->setEnabled(stub_is_valid);
   this->ui.buttonInfoMoveDown->setEnabled(stub_is_valid);
   this->ui.buttonInfoDelete->setEnabled(stub_is_valid);
}

bool QuestDialogueTabBody::_can_delete_selected_topic() const {
   auto* view = this->ui.topics;
   if (view->model() != this->_models.topics.branched)
      return true;

   auto  rows = view->selectionModel()->selectedRows();
   if (rows.isEmpty())
      return false;
   auto* node = this->_models.topics.branched->node(rows[0].row());
   if (!node)
      return false;

   if (node->parent && node == node->parent->starting_topic)
      return false;
   return _can_ever_override_form(node->stub);
}

dovah::form_stub* QuestDialogueTabBody::_quest() const {
   if (auto* ds = this->datastore())
      return ds->get_quest();
   return nullptr;
}

dovah::form_stub* QuestDialogueTabBody::_spawn_branch(QString branch_editor_id, QString topic_editor_id) {
   auto* quest = this->_quest();
   assert(quest != nullptr);
   if (!_can_create_branch_in(quest))
      return nullptr;

   auto& editor = DovahKitCore::get();

   dovah::form_stub* branch = nullptr;
   dovah::form_stub* topic  = nullptr;
   //
   // Create the branch:
   //
   {
      auto request = editor.request_form_creation(dovah::form_type::dialogue_branch);
      request.editorID = branch_editor_id.toStdString();
      branch = request.commit();
   }
   auto b_loaded = branch->load().ptr_cast<dovah::loaded_forms::DialogueBranch>();
   assert(b_loaded != nullptr);
   {
      emit editor.formModificationImminent(branch);
      b_loaded->owning_quest.set(*b_loaded, quest);
      emit editor.formModified(branch);
   }
   //
   // Create the topic:
   //
   topic = this->_spawn_topic(topic_editor_id, branch, 'CUST');
   {
      emit editor.formModificationImminent(branch);
      b_loaded->starting_topic.set(*b_loaded, topic);
      emit editor.formModified(branch);
   }
   return branch;
}
dovah::form_stub* QuestDialogueTabBody::_spawn_topic(QString editor_id, dovah::form_stub* branch, uint32_t subtype_signature) {
   auto* quest = this->_quest();
   assert(quest != nullptr);
   if (!_can_create_topic_in(quest, branch))
      return nullptr;

   auto& editor = DovahKitCore::get();

   auto request = editor.request_form_creation(dovah::form_type::topic);
   request.editorID = editor_id.toStdString();
   auto* topic = request.commit();

   auto t_loaded = topic->load().ptr_cast<dovah::loaded_forms::Topic>();
   assert(t_loaded != nullptr);
   {
      emit editor.formModificationImminent(topic);
      {
         for (size_t i = 0; i < dovah::dialogue::all_topic_subtypes.size(); ++i) {
            if (dovah::dialogue::all_topic_subtypes[i].signature == subtype_signature) {
               t_loaded->data.subtype = i;
               break;
            }
         }
         t_loaded->data.category = this->_category;
         t_loaded->subtype       = subtype_signature;
      }
      t_loaded->owning_forms.quest.set(*t_loaded,  quest);
      t_loaded->owning_forms.branch.set(*t_loaded, branch);
      emit editor.formModified(topic);
   }
   return topic;
}
dovah::form_stub* QuestDialogueTabBody::_spawn_info(dovah::form_stub* topic) {
   auto* quest = this->_quest();
   assert(quest != nullptr);

   auto& editor = DovahKitCore::get();

   auto request = editor.request_form_creation(dovah::form_type::topic_info);
   request.set_parent_form(topic);
   auto* info = request.commit();

   return info;
}


#pragma region UI button handlers
   #pragma region Branches
      void QuestDialogueTabBody::_branch_button_new() {
         if (!_can_create_branch_in(this->_quest()))
            return;

         QString branch_editor_id;
         QString topic_editor_id;
         {
            bool ok = false;
            branch_editor_id = QInputDialog::getText(this, tr("Set editor ID"), tr("Editor ID for new branch:"), QLineEdit::Normal, "", &ok);
            if (!ok)
               return;
            topic_editor_id = QInputDialog::getText(this, tr("Set editor ID"), tr("Editor ID for new topic:"), QLineEdit::Normal, "", &ok);
            if (!ok)
               return;
         }
         dovah::form_stub* branch_stub = nullptr;
         dovah::form_stub* topic_stub  = nullptr;
         try {
            branch_stub = this->_spawn_branch(branch_editor_id, topic_editor_id);
         } catch (const dovah::exceptions::form_creation_failed& ex) {
            _report_form_create_error(this, ex.code);
         }
         if (branch_stub) {
            if (topic_stub)
               this->select_topic(topic_stub);
            else
               this->select_branch(branch_stub);
         }
      }
      void QuestDialogueTabBody::_branch_button_edit() {
         auto* stub = selected_branch();
         if (!stub)
            return;
         //open_edit_dialog_for_form(*stub, this);
         open_edit_dialog_for_form(*stub);
      }
      void QuestDialogueTabBody::_branch_button_delete() {
         auto* stub = selected_branch();
         if (!stub || !_can_ever_override_form(stub))
            return;
         DovahKitCore::get().delete_form(*stub, this);
      }
   #pragma endregion
   #pragma region Topics
      void QuestDialogueTabBody::_topic_button_new() {
         auto* branch = this->selected_branch();
         if (!_can_create_topic_in(this->_quest(), branch))
            return;

         uint32_t subtype = 0;
         switch (this->_category) {
            case dovah::dialogue::category::topic:
               if (!branch)
                  return;
               subtype = 'CUST';
               break;
            case dovah::dialogue::category::scene:
               subtype = 'SCEN';
               break;
            default:
               subtype = _pick_subtype(this->datastore(), this->_category, this);
               if (!subtype)
                  return;
               break;
         }

         QString topic_editor_id;
         {
            bool ok = false;
            topic_editor_id = QInputDialog::getText(this, tr("Set editor ID"), tr("Editor ID for new topic:"), QLineEdit::Normal, "", &ok);
            if (!ok)
               return;
         }
         dovah::form_stub* stub = nullptr;
         try {
            stub = this->_spawn_topic(topic_editor_id, branch, subtype);
         } catch (const dovah::exceptions::form_creation_failed& ex) {
            _report_form_create_error(this, ex.code);
         }
         if (stub)
            this->select_topic(stub);
      }
      void QuestDialogueTabBody::_topic_button_edit() {
         auto* stub = selected_topic();
         if (!stub)
            return;
         open_edit_dialog_for_form(*stub, this);
      }
      void QuestDialogueTabBody::_topic_button_delete() {
         auto* stub = selected_topic();
         if (!stub)
            return;
         if (!this->_can_delete_selected_topic())
            return;
         DovahKitCore::get().delete_form(*stub, this);
      }
   #pragma endregion
   #pragma region Infos
      void QuestDialogueTabBody::_info_button_new() {
         auto* topic = this->selected_topic();
         if (!topic)
            return;

         dovah::form_stub* info = nullptr;
         try {
            info = this->_spawn_info(topic);
         } catch (const dovah::exceptions::form_creation_failed& ex) {
            _report_form_create_error(this, ex.code);
         }
         if (info) {
            this->select_info(info);
            open_edit_dialog_for_form(*info, this);
         }
      }
      void QuestDialogueTabBody::_info_button_edit() {
         auto* stub = selected_info();
         if (!stub)
            return;
         open_edit_dialog_for_form(*stub, this);
      }
      void QuestDialogueTabBody::_info_button_move_up() {
         auto* ds = this->datastore();
         if (!ds)
            return;

         auto rows = this->ui.infos->selectionModel()->selectedRows();
         if (rows.isEmpty())
            return;
         auto* item = this->_models.infos->node(rows[0].row());
         if (!item)
            return;

         ds->reorder_info(*item, -1);
      }
      void QuestDialogueTabBody::_info_button_move_down() {
         auto* ds = this->datastore();
         if (!ds)
            return;

         auto rows = this->ui.infos->selectionModel()->selectedRows();
         if (rows.isEmpty())
            return;
         auto* item = this->_models.infos->node(rows[0].row());
         if (!item)
            return;

         ds->reorder_info(*item, 1);
      }
      void QuestDialogueTabBody::_info_button_delete() {
         auto* stub = selected_info();
         if (!stub || !_can_ever_override_form(stub))
            return;
         DovahKitCore::get().delete_form(*stub, this);
      }
   #pragma endregion
#pragma endregion

dovah::form_stub* QuestDialogueTabBody::selected_branch() const {
   auto rows = this->ui.branches->selectionModel()->selectedRows();
   if (rows.isEmpty())
      return nullptr;
   return this->_models.branches->data(rows[0], QuestDialogueBranchesModel::FormStubRole).value<dovah::form_stub*>();
}
dovah::form_stub* QuestDialogueTabBody::selected_topic() const {
   auto* view = this->ui.topics;
   auto  rows = view->selectionModel()->selectedRows();
   if (rows.isEmpty())
      return nullptr;
   return view->model()->data(rows[0], Qt::UserRole).value<dovah::form_stub*>();
}
dovah::form_stub* QuestDialogueTabBody::selected_info() const {
   auto rows = this->ui.infos->selectionModel()->selectedRows();
   if (rows.isEmpty())
      return nullptr;
   return this->_models.infos->data(rows[0], QuestDialogueTopicInfosModel::FormStubRole).value<dovah::form_stub*>();
}

void QuestDialogueTabBody::select_branch(dovah::form_stub* stub) {
   auto* view  = this->ui.branches;
   auto* model = this->_models.branches;
   if (!stub) {
      this->_reset_selection_of(view);
      this->_branch_selection_changed();
      return;
   }

   size_t i = model->index_of(*stub);
   if (i == (size_t)-1)
      return;

   view->selectionModel()->select(
      {
         model->index(i, 0, {}),
         model->index(i, model->columnCount() - 1, {})
      },
      QItemSelectionModel::SelectionFlag::ClearAndSelect
   );
}
void QuestDialogueTabBody::select_topic(dovah::form_stub* stub) {
   auto* view = this->ui.topics;
   if (!stub) {
      this->_reset_selection_of(view);
      this->_topic_selection_changed();
      return;
   }

   QModelIndex tl;
   QModelIndex br;
   if (this->_category == dovah::dialogue::category::topic) {
      auto* branch_stub = dovah::form_stub_helpers::get_dialogue_topic_branch(*stub);
      if (!branch_stub)
         return;
      this->select_branch(branch_stub);

      auto*  model = this->_models.topics.branched;
      size_t i     = model->index_of(*stub);
      if (i == (size_t)-1)
         return;
      tl = model->index(i, 0, {});
      br = model->index(i, model->columnCount() - 1, {});
   } else {
      auto* branch_stub = dovah::form_stub_helpers::get_dialogue_topic_branch(*stub);
      if (branch_stub)
         return;
      
      auto*  model = this->_models.topics.branchless;
      size_t i     = model->index_of(*stub);
      if (i == (size_t)-1)
         return;
      tl = model->index(i, 0, {});
      br = model->index(i, model->columnCount() - 1, {});
   }
   view->selectionModel()->select(
      { tl, br },
      QItemSelectionModel::SelectionFlag::ClearAndSelect
   );
}
void QuestDialogueTabBody::select_info(dovah::form_stub* stub) {
   auto* view = this->ui.infos;
   if (!stub) {
      this->_reset_selection_of(view);
      this->_info_selection_changed();
      return;
   }

   auto* parent = stub->get_parent_form();
   if (parent && parent->form_type != dovah::form_type::topic)
      parent = nullptr;
   this->select_topic(parent);
   if (!parent)
      return;

   auto*  model = this->_models.infos;
   size_t i     = model->index_of(*stub);
   if (i == (size_t)-1)
      return;

   view->selectionModel()->select(
      {
         model->index(i, 0, {}),
         model->index(i, model->columnCount() - 1, {})
      },
      QItemSelectionModel::SelectionFlag::ClearAndSelect
   );
}