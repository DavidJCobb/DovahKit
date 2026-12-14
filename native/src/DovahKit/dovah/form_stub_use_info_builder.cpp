#include "./form_stub_use_info_builder.h"
#include "./form_stub.h"
#include "./form_stub_use_info_builder_form_specific_data.h"
#include "./use_info/entry.h"
#include "./use_info/entry_flags/base.h"
#include "./use_info/outbound_build_context.h"
#include "./files/tes_file_reading/threaded_load_order_use_info_builder.h"

namespace dovah {
   form_stub_use_info_builder::form_stub_use_info_builder(use_info::outbound_build_context& context, form_stub& s) : _context(context), _stub(s) {
   }
   form_stub_use_info_builder::~form_stub_use_info_builder() {
      if (auto*& p = this->_form_specific_data) {
         delete p;
         p = nullptr;
      }
   }

   void form_stub_use_info_builder::add_outbound_reference(uint32_t toFormID, use_info::entry_flag_underlying_type flags) {
      if (++this->_pending.size < preallocated_array_size) {
         this->_pending.fixed[this->_pending.size - 1] = _pending_entry(toFormID, flags);
      } else {
         this->_pending.extra.emplace_back(toFormID, flags);
      }
   }
   void form_stub_use_info_builder::cancel_outbound_reference(uint32_t toFormID, use_info::entry_flag_underlying_type flags) {
      auto full = this->_pending.size;
      auto size = std::min(full, preallocated_array_size);
      for (size_t i = 0; i < size; ++i) {
         auto& entry = this->_pending.fixed[i];
         if (entry.target_id == toFormID && entry.flags == flags) {
            entry = _pending_entry();
            return;
         }
      }
      auto& list = this->_pending.extra;
      size = list.size();
      for (size_t i = 0; i < size; ++i) {
         auto& entry = list[i];
         if (entry.target_id == toFormID && entry.flags == flags) {
            list.erase(list.begin() + i);
            return;
         }
      }
   }


   void form_stub_use_info_builder::commit() {
      if (auto* fsd = this->_form_specific_data) {
         fsd->commit(*this); // calls `add_outbound_reference`, which we then handle below
      }
      size_t size = this->_pending.size;
      if (!size)
         return;
      if (size > preallocated_array_size)
         size = preallocated_array_size;

      auto& flo    = this->_stub.get_owning_load_order();
      auto& worker = this->_context.worker;
      auto _commit_id = [this, &flo, &worker](uint32_t form_id, uint32_t flags) {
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
         auto* used_stub = flo.get_form(form_id, false);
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
         list.emplace_hint(hint, form_id, use_info::entry{
            .other    = used_stub,
            .refcount = 1,
            .flags    = flags,
         });
      };

      for (size_t i = 0; i < size; ++i) {
         auto& entry = this->_pending.fixed[i];
         _commit_id(entry.target_id, entry.flags);
      }
      for (auto& entry : this->_pending.extra) {
         _commit_id(entry.target_id, entry.flags);
      }
      this->clear_pending_use_info();
   }
   
   [[nodiscard]] form_stub_use_info_builder* form_stub_use_info_builder::spawn_subordinate() const noexcept {
      auto sub = new form_stub_use_info_builder(this->_context, this->_stub);
      sub->_is_final_file     = this->_is_final_file;
      sub->_last_record_flags = this->_last_record_flags;
      sub->is_partial_record  = this->is_partial_record;
      return sub;
   }
   [[nodiscard]] form_stub_use_info_builder form_stub_use_info_builder::spawn_subordinate_on_stack() const noexcept {
      auto sub = form_stub_use_info_builder(this->_context, this->_stub);
      sub._is_final_file     = this->_is_final_file;
      sub._last_record_flags = this->_last_record_flags;
      sub.is_partial_record  = this->is_partial_record;
      return sub;
   }
   
   void form_stub_use_info_builder::clear_pending_use_info() noexcept {
      if (auto* fsd = this->_form_specific_data) {
         fsd->clear();
      }
      this->_pending.size = 0;
      this->_pending.extra.clear();
   }
   void form_stub_use_info_builder::clear_all_prior_use_info() const noexcept {
      use_info::entry parent_entry;
      //
      auto& stub = this->_stub;
      for (auto& pair : stub.outbound) {
         auto& entry = pair.second;
         if (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::base::parent))
            parent_entry = entry;
      }
      stub.outbound.clear();
      if (auto* parent = parent_entry.other) {
         //
         // Do not clear parent/child relationships.
         //
         parent_entry.refcount = 1;
         stub.outbound[parent->formID] = parent_entry;
      }
   }

   form_stub_use_info_builder::form_specific_data* form_stub_use_info_builder::get_form_specific_data() {
      if (auto* p = this->_form_specific_data)
         return p;
      this->_form_specific_data = new form_specific_data;
      return this->_form_specific_data;
   }
}