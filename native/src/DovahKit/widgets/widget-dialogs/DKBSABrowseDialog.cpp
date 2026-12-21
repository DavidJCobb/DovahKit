#include "DKBSABrowseDialog.h"
#include <QApplication>
#include <QBoxLayout>
#include <QDir>
#include <QFileDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QToolBar>
#include "../../helpers/cpuinfo.h"
#include "../widget-models/DKBSACollectionModel.h"
#include "../DKBreadcrumbBar.h"
#include "../../editor/core.h"

//
// NOTE: Paths in BSAs are retained in-memory as lowercase, and they're represented 
// in the model backend the same way. However, the model uses case-sensitive searches 
// because those are faster. Accordingly, if we're taking a path or filename from the 
// "outside world," we have to force it to lowercase (and use QDir::cleanPath when 
// applicable).
//

namespace {
   //
   // In the Windows 10 shell, if there are enough icons in an icon-view listing to wrap 
   // onto multiple rows, then Windows inserts padding between columns in order to ensure 
   // that there isn't empty space on the righthand side of the window. This constexpr 
   // bool controls whether we mimic that behavior.
   // 
   // We do this by expanding our QListView's gridSize in order to fill the empty space, 
   // counting on the fact that items will be centered horizontally within their grid 
   // spaces. This does introduce an issue: if we're making items wider, then text will 
   // wrap and elide differently. We mitigate that with a QStyledItemDelegate subclass, 
   // which forcibly constrains items' rects, counting on the fact that the gridSize 
   // height is always the desired square dimensions.
   // 
   // We of course change the gridSize when the list view is resized; we listen for that 
   // using an eventFilter.
   // 
   // The effect is slightly jerky due to the fact that we're stuck using integer sizes; 
   // there may be small bits of extra space on the righthand side for the same reason. 
   // If we were using a custom QAbstractItemView subclass, we could use floating-point 
   // positions and simply "carry" subpixels over from item to item until we come up 
   // with a whole pixel, thereby ensuring that integer division doesn't cause us to 
   // "lose" pixels. Alas, that's not possible here.
   //
   constexpr bool padding_between_icon_columns = true;
}

/*static*/ DKBSABrowseDialog::PathWarnings DKBSABrowseDialog::checkPath(const QString& path, SpecialValidation options) {
   using _  = DKBSABrowseDialog::PathWarning;
   using PW = DKBSABrowseDialog::PathWarnings;
   //
   // This function should receive paths WITHOUT the Data directory prefix. However, explanatory 
   // comments describing issues in Bethesda's path handling will use examples which include the 
   // Data directory prefix, for clarity.
   //
   PW out = {};
   //
   auto pathname       = QStringView(path);
   auto last_separator = std::max(path.lastIndexOf('/'), path.lastIndexOf('\\'));
   if (last_separator >= 0) {
      pathname = pathname.left(last_separator);
      if (pathname.contains('.'))
         //
         // Some file-handling functions in the game engine blindly find the file extension 
         // by searching for the last period in the path, without checking whether that 
         // period comes after the last path separator. Theoretically this would only 
         // break things when looking up a file that has no extension (which would break 
         // for other reasons), by leading the game to regard the period and all following 
         // content as the extension (and likely truncating it; see below). That shouldn't 
         // happen given that files without an extension are broken for other reasons anyway, 
         // but periods in folder names still seem like something to avoid.
         //
         out |= _::PeriodInFolderName;
   }
   if (pathname.startsWith(QLatin1String("data"), Qt::CaseInsensitive)) {
      if (pathname.size() > 4 && (pathname[4] == '/' || pathname[4] == '\\')) {
         //
         // Paths like "Data/Data/foo.dds" may be supplied as "Data/foo.dds", but in that case, 
         // the game will think it's already prefixed and fail to add the prefix as required.
         //
         out |= _::DoubleDataDirectory;
      } else {
         //
         // Paths like "Data/Dataaaaa/foo.dds" may be encoded as "Dataaaaa/foo.dds", and if so, 
         // the game may think it's already prefixed and fail to add the prefix as required. 
         // This is because some functions only test whether the first four letters are "data" 
         // without testing for a path separator.
         //
         out |= _::FirstFolderIsDataSuperstring;
      }
   }
   //
   // Check filename for correctness:
   //
   {
      auto filename  = QStringView(path);
      auto extension = QStringView();
      if (last_separator >= 0)
         filename = filename.mid(last_separator + 1);
      auto period = filename.lastIndexOf('.');
      if (period < 0) {
         //
         // Some path-handling functions in the game engine consider a file path invalid if there 
         // is no file extension.
         //
         out |= _::NoFileExtension;
      } else {
         extension = filename.mid(period + 1);
         filename  = filename.left(period);
         if (extension.size() > 9)
            //
            // Some path-handling functions in the game engine truncate file extensions to ten bytes 
            // including the period.
            //
            out |= _::FileExtensionTooLong;
      }
      if (options == SpecialValidation::ArmorAddonModel) {
         auto underscore = filename.lastIndexOf('_');
         if (underscore < 0 || underscore != filename.size() - 2) {
            //
            // The filename has no underscore, or the last underscore is not the penultimate 
            // character.
            //
            out |= _::ArmorAddonSuffixMissing;
            if (underscore >= 0)
               //
               // When the game loads an ArmorAddon mesh, it clips the filename at its last underscore, 
               // if any, and then appends the desired weight suffix ("_0" or "_1"). If the filename 
               // doesn't contain the right suffix, but does contain underscores, then it will be 
               // mishandled.
               //
               out |= _::ArmorAddonSuffixConfusable;
         } else {
            //
            // The penultimate character is an underscore, but does the filename end in _0 or _1?
            //
            QChar c = filename.last();
            if (c != '0' && c != '1') {
               out |= _::ArmorAddonSuffixMissing;
               out |= _::ArmorAddonSuffixConfusable;
            }
         }
      }
   }
   //
   // BSA files (and any ESP-side strings in general) have no defined encoding, so in practice, 
   // only ASCII is safe to use. The game may mishandle file paths with non-ASCII glyphs, either 
   // failing to find any file at all or finding the wrong file (essentially due to mojibake).
   // 
   // Check for any non-ASCII characters:
   //
   if (cobb::cpuinfo::get().extension_support.sse_2) {
      auto view = QStringView(path);
      auto base = _mm_set1_epi8(0x7F);
      auto size = view.size();
      auto data = view.utf16();
      //
      constexpr size_t chars_per_byte   = sizeof(*data);
      constexpr size_t chars_per_dqword = 16 / chars_per_byte;
      //
      // String data is UTF-16. That's a two-byte encoding, but non-ASCII characters 
      // will always consist of at least one byte above 0x7F, so we can blindly test 
      // it as bytes using SSE intrinsics.
      //
      decltype(size) i = 0;
      for (; i + (chars_per_dqword - 1) < size; i += chars_per_dqword) {
         //
         // The byte-comparison intrinsics assume signed bytes, which we don't want, so 
         // let's instead try an alternate approach:
         // 
         // for (std::byte c : data) {
         //    auto d = std::max(c, 0x7F);
         //    d = (d == 0x7F) ? 0xFF : 0x00;
         //    if (d != 0xFF) {
         //       fail = true;
         //       break;
         //    }
         // }
         //
         auto c = _mm_loadu_si128((const __m128i*)(data + i));
         auto d = _mm_max_epu8(c, base);
         d = _mm_cmpeq_epi8(d, base);
         if (!_mm_test_all_ones(d)) {
            out |= _::NonASCIIPathComponent;
            break;
         }
      }
      if (!(out & _::NonASCIIPathComponent)) {
         for (; i < size; ++i) {
            if (data[i] > 0x7F) {
               out |= _::NonASCIIPathComponent;
               break;
            }
         }
      }
   } else {
      for (const auto c : path) {
         if (c.unicode() > 0x7F) {
            out |= _::NonASCIIPathComponent;
            break;
         }
      }
   }
   //
   // All checks run.
   //
   return out;
}

void DKBSABrowseDialogItemDelegate::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const {
   QStyledItemDelegate::initStyleOption(option, index);
   //
   if constexpr (padding_between_icon_columns) {
      auto& rect = option->rect;
      auto  h    = rect.height();
      auto  w    = rect.width();
      if (h && h < w) {
         auto d = (w - h) / 2;
         rect.setWidth(h);
         rect.moveLeft(rect.x() + d);
      }
   }
}

DKBSABrowseDialog::DKBSABrowseDialog(QWidget* parent) : QDialog(parent) {
   auto* style = QApplication::style();
   {
      std::filesystem::path path;
      //
      auto& editor = DovahKitCore::get();
      editor.get_game_path(path, editor.get_current_game());
      //
      this->state._looseFilePath = QDir::cleanPath(QString::fromUtf8((const char*)path.u8string().c_str()) + "/Data");
      if (QDir(this->state._looseFilePath).exists() == false) {
         this->state._looseFilePath.clear();
      }
   }
   //
   this->setSizeGripEnabled(true);
   this->resize(600, 250);
   this->setMinimumSize(400, 150);
   //
   auto* path = this->subwidgets.path     = new DKBreadcrumbBar(this);
   auto* view = this->subwidgets.view     = new QListView(this);
   auto* name = this->subwidgets.filename = new QLineEdit(this);
   {
      auto* layout = new QVBoxLayout(this);
      layout->setContentsMargins({ 0, 0, 0, 0 });
      layout->setSpacing(0);
      {
         auto* toolbar = new QToolBar(this);
         layout->setMenuBar(toolbar);
         //
         auto* up = this->subwidgets.upOneLevel = new QToolButton(this);
         up->setIcon(style->standardIcon(QStyle::SP_FileDialogToParent));
         up->setShortcut(Qt::Key::Key_Up | Qt::KeyboardModifier::AltModifier);
         up->setToolTip(tr("Up one level (Alt + Up Arrow)"));
         QObject::connect(up, &QToolButton::clicked, this, &DKBSABrowseDialog::upOneLevel);
         //
         {
            auto sp = path->sizePolicy();
            sp.setHorizontalStretch(1);
            path->setSizePolicy(sp);
         }
         //
         auto* vc = this->subwidgets.viewMode = new QToolButton(this);
         {
            auto* menu = new QMenu(vc);
            auto* action_list = new QAction(tr("List view"), menu);
            auto* action_grid = new QAction(tr("Icon view"), menu);
            action_list->setIcon(style->standardIcon(QStyle::SP_FileDialogListView));
            action_grid->setIcon(style->standardIcon(QStyle::SP_FileDialogContentsView));
            QObject::connect(action_list, &QAction::triggered, this, [this]() { this->setViewMode(QListView::ViewMode::ListMode); });
            QObject::connect(action_grid, &QAction::triggered, this, [this]() { this->setViewMode(QListView::ViewMode::IconMode); });
            menu->addAction(action_list);
            menu->addAction(action_grid);
            vc->setMenu(menu);
            //
            vc->setIcon(style->standardIcon(QStyle::SP_FileDialogListView));
            //
            vc->setPopupMode(QToolButton::ToolButtonPopupMode::MenuButtonPopup);

            QObject::connect(vc, &QToolButton::pressed, this, &DKBSABrowseDialog::cycleViewMode);
         }
         //
         toolbar->addWidget(up);
         toolbar->addWidget(path);
         toolbar->addWidget(vc);
      }
      layout->addWidget(view, 1);
      {
         auto* bottom = new QVBoxLayout();
         bottom->setContentsMargins({
            style->pixelMetric(QStyle::PM_LayoutLeftMargin),
            style->pixelMetric(QStyle::PM_LayoutTopMargin),
            std::max(style->pixelMetric(QStyle::PM_LayoutRightMargin), style->pixelMetric(QStyle::PM_SizeGripSize)),
            style->pixelMetric(QStyle::PM_LayoutBottomMargin),
         });
         bottom->setSpacing(style->pixelMetric(QStyle::PM_LayoutVerticalSpacing));
         layout->addLayout(bottom, 0);
         //
         {  // Filename row
            auto* label  = new QLabel(tr("File &name:"), this);
            label->setBuddy(name);
            //
            auto* nested = new QHBoxLayout();
            nested->addSpacing(100);
            nested->addWidget(label);
            nested->addWidget(name);
            bottom->addLayout(nested, 0);
         }
         {  // Buttons row
            auto* nested = new QHBoxLayout();
            auto* loose  = this->subwidgets.pickLoose  = new QPushButton(tr("Loose file..."), this);
            auto* ok     = this->subwidgets.buttonOK   = new QPushButton(tr("&Open"), this);
            auto* cancel = this->subwidgets.buttonQuit = new QPushButton(tr("Cancel"), this);
            nested->addStretch(0);
            nested->addWidget(loose);
            nested->addWidget(ok);
            nested->addWidget(cancel);
            bottom->addLayout(nested, 0);
            //
            if (this->state._looseFilePath.isEmpty()) {
               loose->setEnabled(false);
            } else {
               QObject::connect(loose, &QPushButton::clicked, this, &DKBSABrowseDialog::offerLooseFile);
            }
            QObject::connect(ok,     &QPushButton::clicked, this, &DKBSABrowseDialog::_ok_button_clicked);
            QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
         }
      }
      QWidget::setTabOrder(this->subwidgets.upOneLevel, this->subwidgets.path);
      QWidget::setTabOrder(this->subwidgets.path,       this->subwidgets.viewMode);
      QWidget::setTabOrder(this->subwidgets.viewMode,   this->subwidgets.view);
      QWidget::setTabOrder(this->subwidgets.view,       this->subwidgets.filename);
      QWidget::setTabOrder(this->subwidgets.filename,   this->subwidgets.pickLoose);
      QWidget::setTabOrder(this->subwidgets.pickLoose,  this->subwidgets.buttonOK);
      QWidget::setTabOrder(this->subwidgets.buttonOK,   this->subwidgets.buttonQuit);
   }
   //
   auto* model = new DKBSACollectionModel(this);
   this->model = model;
   view->setSpacing(0);
   view->setUniformItemSizes(true);
   view->setBatchSize(200);
   view->setLayoutMode(QListView::LayoutMode::Batched);
   view->setModel(model);
   view->installEventFilter(this);
   this->item_delegates.icon = new DKBSABrowseDialogItemDelegate(view);
   this->item_delegates.list = new QStyledItemDelegate(view);
   {
      path->setModel(model);
   }
   QObject::connect(model, &QAbstractItemModel::modelReset, this, [this, view, model]() {
      if (this->state.pathStem.isEmpty())
         return;
      this->state.pathStemIndex = model->indexOfFolder(this->state.pathStem);
      this->_set_current_directory_qmi(this->state.pathStemIndex);
   });
   QObject::connect(view, &QAbstractItemView::doubleClicked, this, &DKBSABrowseDialog::openNode);
   //
   QObject::connect(path, &DKBreadcrumbBar::currentIndexChanged, this, &DKBSABrowseDialog::_breadcrumb_qmi_changed);
   QObject::connect(name, &QLineEdit::textEdited, this, [this]() {
      this->state._typed_more_recently_than_listview = true;
   });
   QObject::connect(name, &QLineEdit::returnPressed, this, [this, name]() {
      this->_try_navigate(name->text());
   });
   //
   // Navigation/selection events:
   //
   QObject::connect(this, &DKBSABrowseDialog::directoryEntered, this, [this](const QString& path) {
      this->subwidgets.path->setPath(path);
      //
      if (auto* sm = this->subwidgets.view->selectionModel()) {
         sm->clear(); // this doesn't occur automatically when changing the root index, unfortunately
      }
      this->subwidgets.filename->setText(QString());
   });
   if (auto* sm = view->selectionModel()) {
      QObject::connect(sm, &QItemSelectionModel::selectionChanged, this, [this]() {
         this->state._typed_more_recently_than_listview = false;
         this->_updateFilenameTextFromSelection();
      });
   }

   // when the dialog is shown, put initial focus in the filename-typing box
   this->subwidgets.filename->setFocus();
}

QString DKBSABrowseDialog::directory() const noexcept {
   auto qmi = this->_current_directory_qmi();
   if (qmi.isValid())
      return this->model->data(qmi, DKBSACollectionModel::FullPathRole).toString();
   return {};
}

/*static*/ QString DKBSABrowseDialog::getOpenFileName(
   QWidget* parent,
   const QString& caption,
   const QString& pathStem,
   const QString& initial,
   const QString& filter,
   QString* selectedFilter,
   DialogOptions extra
) {
   auto* dialog = new DKBSABrowseDialog(parent);
   dialog->setWindowTitle(caption);
   dialog->setPathStem(pathStem);
   if (extra.backend)
      dialog->setBackend(extra.backend);
   if (extra.specialValidation)
      dialog->setSpecialValidation(extra.specialValidation);
   if (!initial.isEmpty())
      dialog->setDirectoryAndFile(initial);
   else if (!pathStem.isEmpty())
      dialog->setDirectory(pathStem);
   dialog->setWindowModality(Qt::WindowModality::WindowModal);
   dialog->exec();
   auto result = dialog->state._finalResult;
   delete dialog;
   return result;
}

void DKBSABrowseDialog::acceptWithFile(const QString& path) {
   auto warnings = checkPath(path, this->state.specialValidation);
   if (warnings != 0) {
      using _ = PathWarning;
      //
      QString message = tr("There are issues with the selected filename or file path, which may cause the game to mishandle this file. Are you sure you wish to use it? Potential problems include:%1");
      QString list;
      if (warnings & _::ArmorAddonSuffixConfusable)
         list += tr("\n\nThis path is for an ArmorAddon file and contains underscores, but does not end in \"_0\" or \"_1\". The game may truncate the filename at the last underscore and then append either of those suffixes, and look for the wrong file.");
      else if (warnings & _::ArmorAddonSuffixMissing)
         list += tr("\n\nThis path is for an ArmorAddon file but does not end in \"_0\" or \"_1\". The game will append one of those suffixes and use whatever file matches.");
      if (warnings & _::DoubleDataDirectory)
         list += tr("\n\nThis path includes a doubled Data directory (e.g. \"data/data/foo.dds\"), so the game may mishandle it when trying to ensure or remove the Data prefix.");
      if (warnings & _::FileExtensionTooLong)
         list += tr("\n\nThe file extension is longer than nine bytes, and may be truncated.");
      if (warnings & _::FirstFolderIsDataSuperstring)
         list += tr("\n\nThe first folder in the path has a name that begins with \"data\", so the game may fail to prepend a Data directory prefix when needed.");
      if (warnings & _::NoFileExtension)
         list += tr("\n\nThis file has no extension, so the game may mistake it for a folder or refuse to load the file.");
      if (warnings & _::NonASCIIPathComponent)
         list += tr("\n\nThe path contains non-ASCII characters. The game uses single-byte paths with no defined encoding, so lookups from a BSA are likely to fail or may load a different file than intended.");
      if (warnings & _::PeriodInFolderName)
         list += tr("\n\nFolders in this path contain periods in their names. The game does not handle this situation sensibly; it's unclear whether problems may result.");
      //
      if (list.isEmpty())
         list = tr("\n\nUnknown problem. DovahKit's developer forgot to program this dialog box to display the issue properly.");
      auto choice = QMessageBox::question(this, tr("Are you sure?"), message.arg(list));
      if (choice == QMessageBox::StandardButton::No)
         return;
   }
   //
   this->state._finalResult = path;
   emit this->fileSelected(path);
   this->accept();
}
void DKBSABrowseDialog::offerLooseFile() {
   //
   // We need to use QStrings for these paths because QDir is inconsistent. A QDir instance 
   // only refers to a path that exists (bubbling upward to the nearest existing folder if 
   // it doesn't), except when it's first created. It's... not a terribly consistent or 
   // clear API, really.
   // 
   // If we want to test whether a file exists in a given folder, without that test being 
   // thrown off by the folder's existence or nonexistence, then we need to keep the paths 
   // as QStrings until it's time to actually run that test.
   //
   QString loose_base = this->state._looseFilePath;
   QString loose_stem = QDir::cleanPath(loose_base + '/' + this->state.pathStem);
   if (!QDir(loose_base).exists()) {
      //
      // Handle the case of the Data directory being deleted at some point after this dialog 
      // was opened (why would the user do that??).
      //
      QMessageBox::critical(this, tr("Error: no loose file directory"), tr("Loose files are supposed to be stored in the following folder, but it doesn't seem to exist on your system:\n\n%1").arg(this->state._looseFilePath));
      return;
   }
   //
   auto dialog = new QFileDialog(this);
   dialog->setOptions(QFileDialog::Option::DontResolveSymlinks | QFileDialog::Option::ReadOnly);
   if (QDir(loose_stem).exists())
      dialog->setDirectory(loose_stem);
   else
      dialog->setDirectory(loose_base);
   dialog->setWindowModality(Qt::WindowModality::WindowModal);
   dialog->setWindowTitle(tr("Select loose file..."));
   QObject::connect(dialog, &QFileDialog::fileSelected, this, [this, loose_stem](const QString& path) {
      if (path.isEmpty())
         return;
      auto rel = QDir(loose_stem).relativeFilePath(path);
      if (rel.startsWith("../")) {
         QMessageBox::critical(this, tr("Error"), tr("You cannot select a file outside of Data/%1.").arg(this->state.pathStem));
         return;
      }
      if (!this->state.pathStem.isEmpty()) {
         rel = this->state.pathStem + '/' + rel;
      }
      this->acceptWithFile(rel);
   });
   QObject::connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
   dialog->show();
}
void DKBSABrowseDialog::openNode(const QModelIndex& index) {
   if (!index.isValid())
      return;
   if (this->model->isFolder(index)) {
      this->_set_current_directory_qmi(index);
   } else if (this->model->isFile(index)) {
      auto data = this->model->data(index, DKBSACollectionModel::FullPathRole);
      if (data.isValid() && data.typeId() == QMetaType::QString) {
         this->acceptWithFile(data.toString());
         return;
      }
      this->reject();
   }
}
void DKBSABrowseDialog::openSelectedNode() {
   this->openNode(this->_selected_node());
}
void DKBSABrowseDialog::cycleViewMode() {
   auto* view = this->subwidgets.view;

   QListView::ViewMode after;
   switch (view->viewMode()) {
      using enum QListView::ViewMode;
      case IconMode:
      default:
         after = ListMode;
         break;
      case ListMode:
         after = IconMode;
         break;
   }
   this->setViewMode(after);
}
void DKBSABrowseDialog::setViewMode(QListView::ViewMode vm) {
   auto* view = this->subwidgets.view;
   if (vm == view->viewMode())
      return;
   view->setUpdatesEnabled(false);
   //
   auto* style  = QApplication::style();
   auto* button = this->subwidgets.viewMode;
   //
   view->setViewMode(vm);
   switch (vm) {
      using _ = decltype(vm);
      case _::ListMode:
         view->setUniformItemSizes(true);
         view->setBatchSize(200);
         view->setResizeMode(QListView::ResizeMode::Fixed);
         view->setFlow(QListView::Flow::TopToBottom);
         view->setGridSize({}); // this actually applies to List Mode, and so must be cleared when switching back from Icon Mode
         view->setSpacing(0);
         view->setVerticalScrollMode(QAbstractItemView::ScrollMode::ScrollPerItem);
         view->setWordWrap(false);
         view->setItemDelegate(this->item_delegates.list);
         button->setIcon(style->standardIcon(QStyle::SP_FileDialogListView));
         break;
      case _::IconMode:
         view->setUniformItemSizes(false);
         view->setBatchSize(100);
         view->setResizeMode(QListView::ResizeMode::Adjust);
         view->setFlow(QListView::Flow::LeftToRight);
         view->setGridSize({ 64, 64 });
         view->setSpacing(2);
         view->setVerticalScrollMode(QAbstractItemView::ScrollMode::ScrollPerPixel); // necessary to fix Qt-side scroll speed issues in icon view
         view->setWordWrap(true); // TODO: not enough, on its own, to allow variable-height rows
         view->setItemDelegate(this->item_delegates.icon);
         this->_updateIconColumnSpacing(QSize(), QSize());
         button->setIcon(style->standardIcon(QStyle::SP_FileDialogContentsView));
         break;
   }
   view->setUpdatesEnabled(true);
}
void DKBSABrowseDialog::upOneLevel() {
   auto index = this->_current_directory_qmi();
   if (!index.isValid())
      return;
   if (index == this->state.pathStemIndex) // don't allow navigating up above the stem
      return;
   auto parent = this->model->parent(index);
   this->_set_current_directory_qmi(parent);
}

void DKBSABrowseDialog::setBackend(DKBSACollectionModelBackend* backend) {
   QString prior = this->directory();
   //
   this->model->setBackend(backend);
   //
   // Setting the backend resets the model and root index, pulling us back to the root. 
   // We need to reacquire the path stem index and, if we were viewing a subfolder, 
   // navigate back into that subfolder.
   //
   this->state.pathStemIndex = this->model->indexOfFolder(this->state.pathStem);
   if (!prior.isEmpty()) {
      this->setDirectory(prior);
      return;
   }
   if (this->state.pathStemIndex.isValid()) {
      this->_set_current_directory_qmi(this->state.pathStemIndex);
   }
}
bool DKBSABrowseDialog::setDirectory(QString path) {
   path = QDir::cleanPath(path).toLower();
   {
      const auto& stem = this->state.pathStem;
      if (!stem.isEmpty())
         if (!path.startsWith(stem))
            return false;
   }
   auto index = this->model->indexOfFolder(path);
   if (!index.isValid())
      return false;
   this->_set_current_directory_qmi(index, path);
   return true;
}
void DKBSABrowseDialog::setDirectoryAndFile(const QString& path) {
   auto ip = QDir::cleanPath(path).toLower();
   
   if (!this->state.pathStem.isEmpty())
      if (!ip.startsWith(this->state.pathStem))
         return;
   auto* view = this->subwidgets.view;
   
   QString filename;
   auto i = ip.lastIndexOf('/');
   {
      auto h = ip.lastIndexOf('\\');
      if (h > i)
         i = h;
   }
   auto j = ip.lastIndexOf('.');
   if (j > i) {
      if (i > 0) {
         filename = ip.mid(i + 1);
         ip = ip.mid(0, i);
      } else {
         filename = ip;
         ip.clear();
      }
   }
   if (!this->setDirectory(ip))
      return;
   if (j > 0 && j > i) {
      auto* sm = view->selectionModel();
      if (!sm)
         return;
      auto index = this->model->indexOfFile(filename, this->_current_directory_qmi());
      if (!index.isValid())
         return;
      sm->setCurrentIndex(index, QItemSelectionModel::SelectionFlag::ClearAndSelect | QItemSelectionModel::SelectionFlag::Current);
   }
}
void DKBSABrowseDialog::setPathStem(const QString& stem) {
   auto& store = this->state.pathStem;
   {
      auto s = stem.toLower();
      if (s == this->state.pathStem)
         return;
      store = QDir::cleanPath(s);
      if (store.startsWith('/'))
         store.remove(0, 1);
   }
   //
   auto* view  = this->subwidgets.view;
   auto* model = qobject_cast<DKBSACollectionModel*>(view->model());
   if (model) {
      this->state.pathStemIndex = model->indexOfFolder(store);
      view->setRootIndex(this->state.pathStemIndex);
   } else {
      this->state.pathStemIndex = {};
   }
   this->subwidgets.path->setForcedStem(this->state.pathStemIndex);
}
void DKBSABrowseDialog::setSpecialValidation(SpecialValidation o) {
   this->state.specialValidation = o;
}

std::expected<QModelIndex, DKBSABrowseDialog::path_resolution_failure> DKBSABrowseDialog::_try_resolve_path(const QModelIndex& relative_to, const QList<QStringView>& segments) {
   const auto size = segments.size();
   if (size == 0)
      return relative_to;
   auto qmi = relative_to;
   for (size_t i = 0; i < size - 1; ++i) {
      auto child_qmi = this->model->indexOfFolder(segments[i].toString().toLower(), qmi);
      if (!child_qmi.isValid()) {
         return std::unexpected(path_resolution_failure::folder_does_not_exist);
      }
      qmi = child_qmi;
   }

   const auto last_segment = segments.back().toString().toLower();
   auto file_qmi = this->model->indexOfFile(last_segment, qmi);
   if (file_qmi.isValid()) {
      return file_qmi;
   }
   auto folder_qmi = this->model->indexOfFolder(last_segment, qmi);
   if (folder_qmi.isValid()) {
      return folder_qmi;
   }
   return std::unexpected(path_resolution_failure::file_does_not_exist);
}

void DKBSABrowseDialog::_breadcrumb_qmi_changed(const QModelIndex& qmi) {
   if (!qmi.isValid())
      return;
   this->_set_current_directory_qmi(qmi);
}
QModelIndex DKBSABrowseDialog::_current_directory_qmi() const noexcept {
   return this->subwidgets.view->rootIndex();
}
QModelIndex DKBSABrowseDialog::_selected_node() const {
   auto* sm = this->subwidgets.view->selectionModel();
   if (!sm)
      return {};
   auto qmi = sm->currentIndex();
   if (!qmi.isValid()) {
      auto sel = sm->selection();
      if (!sel.empty())
         qmi = sel[0].topLeft();
   }
   return qmi;
}
void DKBSABrowseDialog::_set_current_directory_qmi(const QModelIndex& qmi) {
   this->_set_current_directory_qmi(qmi, this->model->fullPathTo(qmi));
}
void DKBSABrowseDialog::_set_current_directory_qmi(const QModelIndex& qmi, QString path) {
   QModelIndex prior = this->_current_directory_qmi();

   auto* view = this->subwidgets.view;
   view->setRootIndex(qmi);
   {
      auto*      widget  = this->subwidgets.path;
      const auto blocker = QSignalBlocker(widget);
      widget->setCurrentIndex(qmi);
   }
   {  // update tooltip for "Up One Level" button
      auto* widget = this->subwidgets.upOneLevel;
      auto  parent = qmi.parent();
      if (parent.isValid()) {
         auto name = parent.data(Qt::DisplayRole).toString();
         widget->setToolTip(tr("Up to \"%1\" (Alt + Up Arrow)").arg(name));
      } else {
         widget->setToolTip(tr("Up one level (Alt + Up Arrow)"));
      }
   }
   {  // update scroll position
      view->scrollToTop();
      if (prior.isValid()) {
         //
         // If navigating from some folder to its parent/ancestor, find the 
         // ancestor that is a direct child of our destination. We want to 
         // focus it.
         //
         QModelIndex focus = prior;
         do {
            auto parent = focus.parent();
            if (parent == qmi)
               break;
            focus = parent;
         } while (focus.isValid());
         if (focus.isValid()) {
            //
            // Place it at the bottom, and select it.
            //
            view->scrollTo(focus, QAbstractItemView::ScrollHint::PositionAtBottom);
            if (auto* sm = view->selectionModel()) {
               // have to delay this to the next event tick in order for it to work
               // because item views can defer layout to the future too
               QTimer::singleShot(0, [sm, focus, this, qmi]() {
                  sm->select(
                     focus,
                     QItemSelectionModel::SelectionFlag::ClearAndSelect | QItemSelectionModel::SelectionFlag::Rows
                  );
               });
            }
         }
      }
   }
   emit this->directoryEntered(path);
}
void DKBSABrowseDialog::_try_navigate(QString path) {
   if (path.isEmpty())
      return;
   const bool   can_be_relative = (path[0] != '/' && path[0] != '\\');
   const auto   segments = QStringView(path).split(QRegularExpression("[/\\\\]"), Qt::SkipEmptyParts);
   const size_t size     = segments.size();
   if (size == 0)
      return;

   std::optional<path_resolution_failure> relative_resolution_failure;
   if (can_be_relative) {
      auto rel_result = this->_try_resolve_path(this->_current_directory_qmi(), segments);
      if (rel_result.has_value()) {
         this->openNode(rel_result.value());
         return;
      }
      relative_resolution_failure = rel_result.error();
   }
   auto abs_result = this->_try_resolve_path(this->state.pathStemIndex, segments);
   if (abs_result.has_value()) {
      this->openNode(abs_result.value());
      return;
   }

   auto _handle_failure = [this, &path, &segments](path_resolution_failure failure, bool navigate) {
      switch (failure) {
         case path_resolution_failure::folder_does_not_exist:
            QMessageBox::critical(
               this,
               tr("Open"),
               tr("%1\nPath does not exist.\nCheck the path and try again.")
                  .arg(path)
            );
            return;
         case path_resolution_failure::file_does_not_exist:
            if (navigate) {
               //
               // All path segments up to the last exist. Navigate to the penultimate 
               // path segment; then error on the last segment not existing. Behavior 
               // is consistent with the Windows Open File dialog as of Windows 10.
               //
               auto ps = segments;
               ps.pop_back();
               if (!ps.empty()) {
                  auto res = this->_try_resolve_path(this->_current_directory_qmi(), ps);
                  assert(res.has_value());
                  auto qmi = res.value();
                  assert(this->model->isFolder(qmi));
                  this->_set_current_directory_qmi(qmi);
               }
            }
            this->subwidgets.filename->setText(segments.back().toString());
            QMessageBox::critical(
               this,
               tr("Open"),
               tr("%1\nFile not found.\nCheck the file name and try again.")
                  .arg(path)
            );
            return;
      }
   };

   if (relative_resolution_failure.has_value()) {
      _handle_failure(relative_resolution_failure.value(), true);
      return;
   }
   _handle_failure(abs_result.error(), false);
}
void DKBSABrowseDialog::_ok_button_clicked() {
   //
   // Windows 10 open-file dialog: if you typed into the filename textbox more recently 
   // than you interacted with the file listing, then clicking "Open" will activate that 
   // filename. This occurs even if the filename textbox doesn't have focus (and even if 
   // that's because you clicked on an inert/background part of the file listing).
   // 
   // If, on the other hand, you selected an item more recently, even if that selection 
   // didn't trigger changes to the content of the filename box, clicking "Open" will 
   // try to navigate into the selected node.
   //
   if (this->state._typed_more_recently_than_listview) {
      this->_try_navigate(this->subwidgets.filename->text());
   } else {
      this->openSelectedNode();
   }
}

void DKBSABrowseDialog::_updateFilenameTextFromSelection() {
   auto* view = this->subwidgets.view;
   auto* sm   = view->selectionModel();
   if (!sm)
      return;
   QString names;
   auto    rows = sm->selectedRows(0);
   for (const auto& qmi : rows) {
      if (!this->model->isFile(qmi))
         continue;
      auto name = this->model->data(qmi, Qt::DisplayRole).toString();
      if (name.isEmpty())
         continue;
      if (rows.size() > 1) {
         names += QString("\"%1\"").arg(name);
      } else {
         names = name;
      }
   }
   this->subwidgets.filename->setText(names);
}
void DKBSABrowseDialog::_updateIconColumnSpacing(QSize old, QSize now) {
   auto* view = this->subwidgets.view;
   if (view->viewMode() != QListView::ViewMode::IconMode)
      return;
   auto* model = view->model();
   if (!model)
      return;
   auto  grid     = view->gridSize();
   auto  per_item = grid.height();
   auto  index    = view->rootIndex();
   auto  count    = model->rowCount(index);
   if (count <= 1) {
      view->setGridSize({ per_item, per_item });
      return;
   }
   //
   QSize size = now - old;
   if (auto* port = view->viewport()) {
      size += port->size();
   } else {
      size += view->contentsRect().size();
   }
   auto space = view->spacing();
   if (count * per_item + (count + 1 * space) <= size.width()) {
      view->setGridSize({ per_item, per_item });
      return;
   }
   //
   auto per_row = size.width() / per_item;
   if (per_row <= 1) {
      view->setGridSize({ per_item, per_item });
      return;
   }
   auto extra = size.width() - (per_row * per_item);
   extra -= (per_row + 1) * space;
   extra /= (per_row);
   view->setGridSize({ per_item + extra, per_item });
}

/*virtual*/ bool DKBSABrowseDialog::eventFilter(QObject* watched, QEvent* event) /*override*/ {
   if constexpr (padding_between_icon_columns) {
      if (event->type() == QEvent::Type::Resize && watched == this->subwidgets.view) {
         auto* casted = (QResizeEvent*)event;
         //
         this->_updateIconColumnSpacing(casted->oldSize(), casted->size());
         return false;
      }
   }
   return false;
}
/*virtual*/ void DKBSABrowseDialog::keyPressEvent(QKeyEvent* event) /*override*/ {
   if (event->key() == Qt::Key::Key_Return) // disable QDialog "auto-default button" behavior; we do not want it
      return;
   QDialog::keyPressEvent(event);
}