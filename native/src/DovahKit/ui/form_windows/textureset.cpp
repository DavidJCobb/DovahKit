#include "./textureset.h"
#include "helpers/bitwise.h"
#include "helpers/miscellaneous.h" // cobb::edit_bit
#include "editor/asset_manager/asset_manager.h"

namespace {
   using decal_type = dovah::loaded_forms::components::decal_data;

   constexpr const bool hide_inapplicable_paths = true;
}

FormDialogTextureSet::FormDialogTextureSet(dovah::form_stub& stub, QWidget* parent) : QDialog(parent) {
   initialize(stub);
   
   QObject::connect(this->ui.flagSpecular, &QCheckBox::toggled, this, [this](bool checked) {
      cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::no_specular_map, !checked);
   });
   QObject::connect(this->ui.flagSkinTexture, &QCheckBox::toggled, this, [this](bool checked) {
      cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::is_skin_textures, checked);
      this->refreshTextureList();
   });
   QObject::connect(this->ui.flagModelSpaceNormals, &QCheckBox::toggled, this, [this](bool checked) {
      cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::has_model_space_normals, checked);
      this->refreshTextureList();
   });
   
   {
      constexpr auto item_flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemNeverHasChildren;
      //
      auto* widget = this->ui.paths;
      widget->setRowCount(8);
      widget->setColumnCount(2);
      for (int i = 0; i < 8; ++i) { // apparently this is not automatic... a cell can "exist" but have no item.
         auto* head = new QTableWidgetItem;
         auto* body = new QTableWidgetItem;
         head->setFlags(item_flags);
         body->setFlags(item_flags);
         widget->setItem(i, 0, head);
         widget->setItem(i, 1, body);
      }
      //
      auto* hh = widget->horizontalHeader();
      auto* vh = widget->verticalHeader();
      //
      hh->setStretchLastSection(true);
      //
      vh->setSectionResizeMode(QHeaderView::ResizeToContents);
      vh->setVisible(false);
   }
   QObject::connect(this->ui.paths, &QTableWidget::currentCellChanged, this, [this](int currentRow, int currentColumn, int previousRow, int previousColumn) {
      auto* widget  = this->ui.editPath;
      auto  blocker = QSignalBlocker(widget);
      if (currentRow >= 0 && currentRow <= 7) {
         if (auto* s = this->form->texture_by_index(currentRow)) {
            auto path = QString::fromStdString(*s);
            //
            widget->setEnabled(true);
            widget->setValue(ui::types::game_file_path("Data\\Textures\\").append(path));
            if (path.isEmpty())
               this->ui.preview->setAsset(nullptr);
            else
               this->ui.preview->setAsset(QLatin1String("textures/") + path);
            return;
         }
      }
      widget->setEnabled(false);
      widget->clear();
      this->_resetTexturePreview();
   });
   QObject::connect(this->ui.editPath, &DKGameFilePicker::valueChanged, this, [this](const ui::types::game_file_path& path) {
      auto  row    = this->ui.paths->currentRow();
      auto* target = this->form->texture_by_index(row);
      if (!target)
         return;
      auto str = path.lexically_relative("Data\\Textures\\").to_string();
      *target = str.toStdString();
      //
      auto* item = this->ui.paths->item(row, 1);
      if (item)
         item->setText(str);
   });
   QObject::connect(this->ui.editPath, &DKGameFilePicker::valueChanged, this, [this](const ui::types::game_file_path& path) {
      auto row = this->ui.paths->currentRow();
      if (row < this->loaded_textures.size())
         this->loaded_textures[row] = DovahKitAssetManager::get().requestAsset(path.to_string()); // TODO: this would result in a fetch with every keystroke if the user types a path; implement editingFinished or throttle it
   });
   //
   this->load();
   this->_resetTexturePreview();
}

namespace {
   void _set_row_text(QTableWidget* widget, int row, const QString& label, const std::string& value) {
      auto* head = widget->item(row, 0);
      auto* body = widget->item(row, 1);
      assert(head);
      assert(body);
      head->setText(label);
      body->setText(QString::fromStdString(value));
   }
   std::string _get_row_value(QTableWidget* widget, int row) {
      auto* body = widget->item(row, 1);
      assert(body);
      return body->text().toStdString();
   }
}
void FormDialogTextureSet::refreshTextureList() {
   bool skin = this->ui.flagSkinTexture->isChecked();
   bool msn  = this->ui.flagModelSpaceNormals->isChecked();
   //
   auto* widget = this->ui.paths;
   _set_row_text(widget, 0, tr("Diffuse",      "TextureSet map name"), this->form->texture_by_index<0>());
   _set_row_text(widget, 1, tr("Normal/Gloss", "TextureSet map name"), this->form->texture_by_index<1>());
   if (skin) {
      _set_row_text(widget, 2, tr("Subsurface Tint",  "TextureSet map name"), this->form->texture_by_index<2>());
      _set_row_text(widget, 3, tr("Detail Map",       "TextureSet map name"), this->form->texture_by_index<3>());
   } else {
      _set_row_text(widget, 2, tr("Environment Mask", "TextureSet map name"), this->form->texture_by_index<2>());
      _set_row_text(widget, 3, tr("Glow",             "TextureSet map name"), this->form->texture_by_index<3>());
   }
   _set_row_text(widget, 4, tr("Height",      "TextureSet map name"), this->form->texture_by_index<4>());
   _set_row_text(widget, 5, tr("Environment", "TextureSet map name"), this->form->texture_by_index<5>());
   _set_row_text(widget, 6, tr("Multilayer",  "TextureSet map name"), this->form->texture_by_index<6>());
   if (msn) {
      _set_row_text(widget, 7, tr("Specular",       "TextureSet map name"), this->form->texture_by_index<7>());
   } else {
      _set_row_text(widget, 7, tr("Backlight Mask", "TextureSet map name"), this->form->texture_by_index<7>());
   }
   //
   for (size_t i = 4; i < 7; ++i) {
      if constexpr (hide_inapplicable_paths) {
         widget->setRowHidden(i, skin);
      } else {
         auto  brush = skin ? QColor(192, 0, 0) : QBrush();
         auto* head  = widget->item(i, 0);
         auto* body  = widget->item(i, 1);
         head->setForeground(brush);
         body->setForeground(brush);
      }
   }
   if constexpr (hide_inapplicable_paths) {
      widget->setRowHidden(7, skin && !msn);
   } else {
      auto  brush = skin ? QColor(192, 0, 0) : QBrush();
      auto* head  = widget->item(7, 0);
      auto* body  = widget->item(7, 1);
      head->setForeground(brush);
      body->setForeground(brush);
   }
   //
   auto row = widget->currentRow();
   if (row >= 0 && widget->isRowHidden(row)) { // deselect the selected row, if we just hid it. (doesn't happen automatically.)
      widget->setCurrentCell(-1, -1);
   }
   //
   if (auto* view = widget->viewport()) {
      view->update(); // Needed when hide_inapplicable_paths is false. Unsure why, but I guess changing text and colors isn't enough, if we're not altering row visibility.
   }
}

void FormDialogTextureSet::_resetTexturePreview() {
   for (size_t i = 0; i < this->loaded_textures.size(); ++i) {
      auto& receptor = this->loaded_textures[i];
      if (receptor != nullptr) {
         this->ui.preview->setAsset(receptor);
         return;
      }
   }
   this->ui.preview->setAsset(nullptr);
}

void FormDialogTextureSet::_load_impl() {
   auto& editor = DovahKitCore::get();
   //
   this->ui.editorID->setText(QString::fromStdString(this->stub->get_editor_id()));
   this->ui.editPath->clear();
   this->ui.flagModelSpaceNormals->setChecked(this->form->texture_flags & loaded_form_type::texture_set_flag::has_model_space_normals);
   this->ui.flagSkinTexture->setChecked(this->form->texture_flags & loaded_form_type::texture_set_flag::is_skin_textures);
   this->ui.flagSpecular->setChecked(!(this->form->texture_flags & loaded_form_type::texture_set_flag::no_specular_map));
   //
   this->ui.decalData->setChecked(this->form->decal_data.has_value());
   if (this->form->decal_data.has_value()) {
      auto& decal = this->form->decal_data.value();
      this->ui.decalAlphaBlend->setChecked(decal.flags & decal_type::flag::alpha_blending);
      this->ui.decalAlphaTest->setChecked(decal.flags & decal_type::flag::alpha_testing);
      this->ui.decalFlagParallax->setChecked(decal.flags & decal_type::flag::parallax);
      this->ui.decalFlagSubtextures->setChecked(!(decal.flags & decal_type::flag::no_subtextures));
      this->ui.decalColor->setColor(QColor(decal.color.r, decal.color.g, decal.color.b));
      this->ui.decalShininess->setValue(decal.shininess);
      this->ui.decalDepth->setValue(decal.depth);
      this->ui.decalMinWidth->setValue(decal.width.min);
      this->ui.decalMaxWidth->setValue(decal.width.max);
      this->ui.decalMinHeight->setValue(decal.height.min);
      this->ui.decalMaxHeight->setValue(decal.height.max);
      this->ui.decalParallaxPasses->setValue(decal.parallax.passes);
      this->ui.decalParallaxScale->setValue(decal.parallax.scale);
   }
   //
   {  // Preload the TXST texture files for previewing.
      auto& am = DovahKitAssetManager::get();
      for (size_t i = 0; i < this->loaded_textures.size(); ++i) {
         auto& receptor = this->loaded_textures[i];
         const auto* path = this->form->texture_by_index(i);
         if (path && !path->empty())
            receptor = am.requestAsset(QLatin1String("textures/") + QString::fromStdString(*path));
      }
   }
   //
   this->refreshTextureList();
}
void FormDialogTextureSet::_save_impl() {
   auto& editor = DovahKitCore::get();
   //
   this->stub->editorID = this->ui.editorID->text().toStdString();
   cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::has_model_space_normals, this->ui.flagModelSpaceNormals->isChecked());
   cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::is_skin_textures,        this->ui.flagSkinTexture->isChecked());
   cobb::edit_bit(this->form->texture_flags, loaded_form_type::texture_set_flag::no_specular_map,         !this->ui.flagSpecular->isChecked());
   //
   auto* widget = this->ui.paths;
   this->form->texture_by_index<0>() = _get_row_value(widget, 0);
   this->form->texture_by_index<1>() = _get_row_value(widget, 1);
   this->form->texture_by_index<2>() = _get_row_value(widget, 2);
   this->form->texture_by_index<3>() = _get_row_value(widget, 3);
   this->form->texture_by_index<4>() = _get_row_value(widget, 4);
   this->form->texture_by_index<5>() = _get_row_value(widget, 5);
   this->form->texture_by_index<6>() = _get_row_value(widget, 6);
   this->form->texture_by_index<7>() = _get_row_value(widget, 7);
   //
   if (this->ui.decalData->isChecked()) {
      if (!this->form->decal_data.has_value())
         this->form->decal_data.emplace();
      auto& decal = this->form->decal_data.value();
      {
         auto c = this->ui.decalColor->color();
         decal.color.r = c.red();
         decal.color.g = c.green();
         decal.color.b = c.blue();
      }
      cobb::edit_bit(decal.flags, decal_type::flag::alpha_blending, this->ui.decalAlphaBlend->isChecked());
      cobb::edit_bit(decal.flags, decal_type::flag::alpha_testing,  this->ui.decalAlphaTest->isChecked());
      cobb::edit_bit(decal.flags, decal_type::flag::parallax,       this->ui.decalFlagParallax->isChecked());
      cobb::edit_bit(decal.flags, decal_type::flag::no_subtextures, !this->ui.decalFlagSubtextures->isChecked());
      decal.width.min  = this->ui.decalMinWidth->value();
      decal.width.max  = this->ui.decalMaxWidth->value();
      decal.height.min = this->ui.decalMinHeight->value();
      decal.height.max = this->ui.decalMaxHeight->value();
      decal.depth      = this->ui.decalDepth->value();
      decal.shininess  = this->ui.decalShininess->value();
      decal.parallax.passes = this->ui.decalParallaxPasses->value();
      decal.parallax.scale  = this->ui.decalParallaxScale->value();
   } else {
      this->form->decal_data = {};
   }
}