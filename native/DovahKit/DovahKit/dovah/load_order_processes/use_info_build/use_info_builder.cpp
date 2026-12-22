#include "./use_info_builder.h"
#include "dovah/_passkeys/build_use_info_during_load.h"
#include "dovah/active_load_order.h"
#include "dovah/form_stub.h"
#include "dovah/form_use_info/entry.h"
#include "dovah/form_use_info/entry_flags/base.h"
#include "./use_info_builder_form_specific_data.h"
#include "./worker_thread.h"

namespace dovah::load_order_processes::use_info_build {
   use_info_builder::use_info_builder(worker_thread& w, form_stub& s) : _worker(w), _stub(s) {
   }
   use_info_builder::~use_info_builder() {
      if (auto*& p = this->_form_specific_data) {
         delete p;
         p = nullptr;
      }
   }

   void use_info_builder::add_outbound_form_use(form_id used_form_id, form_use_info::entry_flag_underlying_type flags) {
      if (!used_form_id)
         return;
      this->_pending_uses.of_forms.push_back(pending_entry{
         .target_id = (bare_form_id)used_form_id,
         .flags     = flags
      });
   }
   void use_info_builder::cancel_outbound_form_use(form_id used_form_id, form_use_info::entry_flag_underlying_type flags) {
      const auto   bare_used_form_id = (bare_form_id)used_form_id;
      const size_t size              = this->_pending_uses.of_forms.size();
      for (size_t i = 0; i < size; ++i) {
         auto& entry = this->_pending_uses.of_forms[i];
         if (entry.target_id == bare_used_form_id && entry.flags == flags) {
            this->_pending_uses.of_forms.erase(this->_pending_uses.of_forms.begin() + i);
            return;
         }
      }
   }

   void use_info_builder::add_outbound_string_use(localization::category category, bare_localized_string_id id) {
      if (id)
         this->_pending_uses.of_strings.for_category(category).push_back(id);
   }

   void use_info_builder::commit() {
      if (this->_parent) {
         if (auto* fsd = this->_form_specific_data) {
            fsd->commit(*this->_parent);
            fsd->clear();
         }

         for (auto& entry : this->_pending_uses.of_forms) {
            this->_parent->_pending_uses.of_forms.push_back(entry);
         }
         this->_pending_uses.of_forms.clear();

         for (const auto category : std::array{
            localization::category::description,
            localization::category::general,
            localization::category::info,
         }) {
            auto& src = this->_pending_uses.of_strings.for_category(category);
            auto& dst = this->_parent->_pending_uses.of_strings.for_category(category);
            dst.reserve(dst.size() + src.size());
            for (auto id : src)
               dst.push_back(id);
            src.clear();
         }

         return;
      }

      if (auto* fsd = this->_form_specific_data) {
         fsd->commit(*this);
         fsd->clear();
      }
      {
         auto& worker = this->_worker;
         auto& alo    = this->_stub.get_load_order();
         auto& fsc    = alo.get_form_stub_collection();

         auto _commit_id = [this, &fsc, &worker](uint32_t form_id, uint32_t flags) {
            if (!form_id)
               return;
         
            auto& stub = this->_stub;
            auto& list = stub.outbound;
            auto  hint = list.lower_bound(form_id);
            if (hint != list.end() && hint->first == form_id) { // form ID already in the outbound-use-info map?
               auto& entry = hint->second;
               ++entry.refcount;
               entry.flags |= flags;
               return;
            }
            //
            // Else we have to do a lookup (and check for the case of a dangling use).
            //
            auto* used_stub = fsc.get_form_by_id(form_id, false);
            if (!used_stub) {
               //
               // Dangling use; store it to be handled later on the main thread.
               //
               auto& dangling = worker.dangling_uses[&stub];
               for (auto& item : dangling) {
                  if (item.form_id == form_id) {
                     ++item.refcount;
                     item.flags |= flags;
                     return;
                  }
               }
               dangling.push_back({
                  .flags    = flags,
                  .form_id  = form_id,
                  .refcount = 1,
               });
               return;
            }
            list.emplace_hint(hint, form_use_info::entry{
               .other    = used_stub,
               .refcount = 1,
               .flags    = flags,
            });
         };

         for (const auto& entry : this->_pending_uses.of_forms) {
            _commit_id(entry.target_id, entry.flags);
         }
         this->_pending_uses.of_forms.clear();
      }

      for (const auto category : std::array{
         localization::category::description,
         localization::category::general,
         localization::category::info,
      }) {
         auto& src = this->_pending_uses.of_strings.for_category(category);
         for (auto id : src)
            this->_stub._add_string_use({}, *this->_source_file, category, id);
         src.clear();
      }
   }
   
   [[nodiscard]] use_info_builder* use_info_builder::spawn_subordinate() noexcept {
      auto sub = new use_info_builder(this->_worker, this->_stub);
      sub->_parent            = this;
      sub->_source_file       = this->_source_file;
      sub->_is_active_file    = this->_is_active_file;
      sub->_is_base_record    = this->_is_base_record;
      sub->_is_final_file     = this->_is_final_file;
      sub->_is_partial_record = this->_is_partial_record;
      return sub;
   }
   [[nodiscard]] use_info_builder use_info_builder::spawn_subordinate_on_stack() noexcept {
      auto sub = use_info_builder(this->_worker, this->_stub);
      sub._parent             = this;
      sub._source_file        = this->_source_file;
      sub._is_active_file     = this->_is_active_file;
      sub._is_base_record     = this->_is_base_record;
      sub._is_final_file      = this->_is_final_file;
      sub._is_partial_record  = this->_is_partial_record;
      return sub;
   }
   
   void use_info_builder::clear_pending_use_info() noexcept {
      if (auto* fsd = this->_form_specific_data) {
         fsd->clear();
      }
      this->_pending_uses.of_forms.clear();
      
      for (const auto category : std::array{
         localization::category::description,
         localization::category::general,
         localization::category::info,
      }) {
         this->_pending_uses.of_strings.for_category(category).clear();
      }
   }
   void use_info_builder::clear_all_prior_form_use_info() const noexcept {
      form_use_info::entry parent_entry;
      //
      auto& stub = this->_stub;
      for (auto& pair : stub.outbound) {
         auto& entry = pair.second;
         if (entry.flags & form_use_info::entry_flag_to_mask(form_use_info::entry_flags::base::parent))
            parent_entry = entry;
      }
      stub.outbound.clear();
      if (auto* parent = parent_entry.other) {
         //
         // Do not clear parent/child relationships.
         //
         parent_entry.refcount = 1;
         stub.outbound[parent->form_id] = parent_entry;
      }
   }

   use_info_builder::form_specific_data* use_info_builder::get_form_specific_data() {
      if (auto* p = this->_form_specific_data)
         return p;
      this->_form_specific_data = new form_specific_data;
      return this->_form_specific_data;
   }
}