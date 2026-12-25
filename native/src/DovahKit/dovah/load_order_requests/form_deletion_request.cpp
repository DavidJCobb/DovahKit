#include "./form_deletion_request.h"
#include "../exceptions/form_deletion_failed.h"
#include "../files/tes_file_reading/file_loader.h"
#include "../files/file_load_order.h"
#include "../forms/Form.h"
#include "../form_stub.h"
#include "../form_stub_addenda.h"
#include "../form_stub_addenda/passkeys/ordered_child_collection.h"
#include "../form_stubs/helpers/get_unique_outbound_use.h"
#include "../exceptions/form_deletion_failed.h"
#include "../load_order_processes/file_save.h"
#include "../forms/factories/construct.h" // can_load_form_data
#include "../use_info/entry_flag_to_mask.h"
#include "../use_info/entry_flags/base.h"
#include "../use_info/entry_flags/dialogue_branch.h"
#include "../use_info/entry_flags/scene.h"
#include "../use_info/entry_flags/topic.h"
#include "../utils/normalize_next_record_id.h"

// For deleting topics that belong solely to a Scene dialogue action:
#include "../forms/Scene.h"
#include "../forms/Topic.h"

namespace {
   using exception  = dovah::exceptions::form_deletion_failed;
   using error_code = exception::error_code;
}

// We could define a template function on `form_deletion_request` which returns a `loaded_form_ptr` 
// based on this expression, but then we'd either have to include `form_stub.h` or forward-declare 
// the loaded-form-pointer template, and I just... don't much feel like doing either right now. The 
// former makes the form stub header more viral, and the latter is brittle (because I want to take 
// the loaded-form-pointer template and refactor it in the future (because it sucks right now)).
#define LOAD_FORM_FROM_STUB(stub) (this->is_mid_save_cleanup ? (stub)->load_even_if_unsafe({}) : (stub)->load())

namespace dovah {
   form_deletion_request::form_deletion_request(file_save_passkey, load_order_processes::file_save& process, form_stub& t)
      : owner(process.active_load_order), target(t)
   {
      this->is_mid_save_cleanup = true;
      this->_common_init();
   }
   form_deletion_request::form_deletion_request(file_load_order& o, form_stub& t) : owner(o), target(t) {
      this->_common_init();
   }
   form_deletion_request::form_deletion_request(form_deletion_request&& other) noexcept : owner(other.owner), target(other.target) {
      std::swap(this->forms_needing_delete, other.forms_needing_delete);
      std::swap(this->seen_stubs, other.seen_stubs);
      //
      this->is_mid_save_cleanup = other.is_mid_save_cleanup;
      //
      this->active_file_prefix = this->owner.expected_active_file_prefix_post_save();
   }
   void form_deletion_request::_common_init() {
      if (!this->owner.active_file)
         throw exception(error_code::no_active_file, this->target);
      if (this->target.is_hardcoded())
         throw exception(error_code::form_is_hardcoded, this->target);
      if (this->target.formID == 0 && !this->owner.is_defined_in_active_file(this->target))
         throw exception(error_code::cannot_delete_id_zero_form_from_dependency, this->target);

      this->active_file_prefix = this->owner.expected_active_file_prefix_post_save();
      
      if (_form_should_be_flagged(this->target)) {
         this->forms_needing_flag.insert(&this->target);
      } else {
         this->forms_needing_delete.insert(&this->target);
      }
      this->seen_stubs.insert(&this->target);
      this->_gather_others(&this->target);
   }
   bool form_deletion_request::_form_should_be_flagged(form_stub& stub) noexcept {
      if (stub.is_hardcoded()) // we don't currently allow any kind of deletion of hardcoded forms, but it never hurts to be prepared for what might change
         return true;
      if (stub.is_none_stub()) // none-stubs represent dangling uses and so should never be flagged as deleted; they should be either wholly deleted or left alone
         return false;
      if (!this->active_file_prefix.contains_form_id(stub.formID)) {
         if (stub.get_nth_source_record_file(0) == this->owner.active_file)
            //
            // A form can be defined in the active file yet stored outside of the active 
            // file's ID range if it's an injected record.
            //
            return false;
         return true;
      }
      return false;
   }
   void form_deletion_request::_gather_others(form_stub* start) {
      //
      // Recursively find all descendant forms that need to be deleted, and ensure that we can load 
      // not only all of the to-be-deleted forms, but also all of their users, in order to sever 
      // uses and set "deleted" flags as necessary.
      //
      if (!start)
         start = &this->target;
      //
      // Don't allow deletion of forms if we don't know how to load the form types in question. Do 
      // allow deletion of none-stubs, since they aren't "real" forms: when we save the active file, 
      // any none-stubs that have since become unreferenced are deleted per this process here.
      // 
      // (None-stubs are created as a means to track dangling uses and prevent newly-created forms 
      // from "filling in" the used form IDs. During save, dangling uses may be cleared, and that 
      // leads to us invoking the normal form-deletion process on the none-stub. If a frontend runs 
      // a deletion request on a none-stub outside of the save process, that should just result in 
      // us forcibly severing uses of the none-stub just as we would any other to-be-deleted form.)
      //
      if (!start->is_none_stub() && !can_load_form_data(start->form_type)) {
         auto ex = exception(error_code::unimplemented_form_type, this->target);
         ex.details.referent = start;
         throw ex;
      }

      for (auto& [other, entry] : start->inbound) {
         if (this->seen_stubs.find(other) != this->seen_stubs.end())
            continue;
         this->seen_stubs.insert(other);
         //
         if (!LOAD_FORM_FROM_STUB(other)) { // Check to ensure we can load all users.
            auto ex = exception(error_code::cannot_load_all_users_of_this_form, this->target);
            ex.details.referent = start;
            ex.details.referrer = other;
            throw ex;
         }
         //
         bool should_delete = false;
         if (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::base::parent)) {
            assert(!other->is_hardcoded() && "How is a hardcoded form a descendant of a form that can be deleted (and in fact is currently being deleted)?");
            should_delete = true;
         } else if (this->delete_dialogue_children) {
            //
            // Quests aren't literally the parents of their contained dialogue branches 
            // and topics, but the design for dialogue is that all dialogue is parented 
            // to a quest, and all dialogue-tree topics are parented to a branch. By 
            // default, deleting either of these "pseudo-parents" will also trigger the 
            // deletion of their "pseudo-children" and downward.
            //
            switch (start->form_type) {
               case dovah::form_type::quest:
                  switch (other->form_type) {
                     case dovah::form_type::dialogue_branch:
                        should_delete = (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::dialogue_branch::parent_quest));
                        break;
                     case dovah::form_type::scene:
                        should_delete = (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::scene::parent_quest));
                        break;
                     case dovah::form_type::topic:
                        should_delete = (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::topic::parent_quest));
                        break;
                  }
                  break;
               case dovah::form_type::dialogue_branch:
                  if (other->form_type == dovah::form_type::topic)
                     should_delete = (entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::topic::parent_branch));
                  break;
            }
         }
         //
         if (should_delete) {
            if (_form_should_be_flagged(*other)) {
               this->forms_needing_flag.insert(other);
            } else {
               this->forms_needing_delete.insert(other);
            }
            this->_gather_others(other);
         }
      }

      if (this->delete_dialogue_children && start->form_type == form_type::scene) {
         //
         // If we're already deleting the scene's parent quest, then we can reasonably 
         // assume that any topics owned by the scene's dialogue actions will be deleted 
         // too. Otherwise, we have to manually do the work of finding those topics.
         //
         bool is_deleting_parent_quest = false;
         auto* quest = dovah::form_stub_helpers::get_unique_outbound_use<use_info::entry_flags::scene::parent_quest>(*start);
         if (quest) {
            if (this->forms_needing_delete.contains(quest) || this->forms_needing_flag.contains(quest))
               is_deleting_parent_quest = true;
         }
         if (!is_deleting_parent_quest) {
            auto loaded = start->load().ptr_cast<loaded_forms::Scene>();
            if (loaded) {
               for (auto& action : loaded->actions) {
                  if (action.type() != loaded_forms::Scene::action_type::dialogue)
                     continue;
                  auto& data  = std::get<loaded_forms::Scene::action::dialogue_data>(action.data);
                  auto* topic = data.topic.get_form_stub();
                  if (topic) {
                     if (this->seen_stubs.contains(topic))
                        continue;
                     this->seen_stubs.insert(topic);
                     //
                     // Only mark the topic for delete if it belongs to the scene's parent quest and if 
                     // its category is "Scene." Otherwise, it's invalid and could potentially belong 
                     // to something else, so leave it be.
                     //
                     auto* topic_quest = dovah::form_stub_helpers::get_unique_outbound_use<use_info::entry_flags::topic::parent_quest>(*topic);
                     if (topic_quest != quest)
                        continue;
                     auto loaded_topic = topic->load().ptr_cast<loaded_forms::Topic>();
                     if (!loaded_topic)
                        continue;
                     if (loaded_topic->subtype != 'SCEN')
                        continue;
                     //
                     // Mark the topic for delete, and grab any descendant forms that need deletion as 
                     // well.
                     //
                     if (_form_should_be_flagged(*topic)) {
                        this->forms_needing_flag.insert(topic);
                     } else {
                        this->forms_needing_delete.insert(topic);
                     }
                     this->_gather_others(topic);
                  }
               }
            }
         }
      }
   }
   void form_deletion_request::_prep_for_delete(form_stub& stub, bool flag) {
      if (auto* parent = stub.get_parent_form()) { // doing this here is a HACK
         if (auto* addenda = parent->addenda) {
            addenda->ordered_children._sever_references_to_deleted_form({}, stub, true);
         }
      }
      stub.sever_all_outbound_references();
      
      std::vector<std::pair<form_stub*, bool>> pending;
      //
      // Gather the forms first. Processing them as we gather them would change use info 
      // and potentially invalidate iterators.
      //
      for (auto& [other, entry] : stub.inbound) {
         pending.push_back({ other, (bool)(entry.flags & use_info::entry_flag_to_mask(use_info::entry_flags::base::parent)) });
      }
      for (auto& [user, user_is_child] : pending) {
         user->set_edited(true);
         {
            auto form = LOAD_FORM_FROM_STUB(user);
            assert(!!form); // our caller, form_deletion_request::commit, is not allowed to fail
            form->sever_outbound_references_to(stub);
         }
         if (user_is_child)
            user->orphan();
         if (user->addenda)
            user->addenda->sever_references_to_deleted_form(stub, flag);
      }
   }

   void form_deletion_request::set_is_mid_save_cleanup(file_save_passkey) {
      this->is_mid_save_cleanup = true;
   }

   std::vector<form_stub*> form_deletion_request::get_forms_pending_delete(bool include_flagged) const noexcept {
      std::vector<form_stub*> out;
      if (include_flagged)
         out.reserve(this->forms_needing_delete.size() + this->forms_needing_flag.size());
      else
         out.reserve(this->forms_needing_delete.size());
      for (auto* stub : this->forms_needing_delete)
         out.push_back(stub);
      if (include_flagged)
         for (auto* stub : this->forms_needing_flag)
            out.push_back(stub);
      return out;
   }
   std::vector<form_stub*> form_deletion_request::get_forms_pending_flagging() const noexcept {
      std::vector<form_stub*> out;
      out.reserve(this->forms_needing_flag.size());
      for (auto* stub : this->forms_needing_flag)
         out.push_back(stub);
      return out;
   }

   //
   // This operation is not allowed to fail, as there's no way to recover from any potential 
   // failures: we can't easily signal which deletion failed, and some other deletions may 
   // have already been carried out.
   //
   void form_deletion_request::commit() noexcept {
      bare_form_id_t lowestID = 0xFFFFFFFF;
      for (auto* stub : this->forms_needing_delete) {
         this->_prep_for_delete(*stub, false);
         //
         auto formID = stub->formID;
         if (formID != 0) {
            if (formID < lowestID)
               lowestID = formID;
            this->owner.forms.erase(formID);
            this->owner.forms_by_type[stub->form_type].erase(formID);
            this->owner.active_file_forms.erase(formID);
            this->owner.active_file_forms_by_type[stub->form_type].erase(formID);
         } else {
            std::erase(this->owner.id_zero_forms.all,    stub);
            std::erase(this->owner.id_zero_forms.active, stub);
         }
         //
         delete stub;
      }
      this->forms_needing_delete.clear();
      if (auto* file = owner.active_file) {
         auto prefix = owner.file_prefix_for(*file);
         auto lowest_tail = prefix.strip_prefix(lowestID);
         auto stored_tail = prefix.strip_prefix(file->header.nextFormID);
         if (stored_tail > lowest_tail) {
            file->header.nextFormID = utils::normalize_next_record_id(lowestID, prefix);
         }
      }
      for (auto* stub : this->forms_needing_flag) {
         this->_prep_for_delete(*stub, true);
         //
         LOAD_FORM_FROM_STUB(stub)->friendly_delete_override(this->owner);
         stub->set_edited(true);
      }
   }
}