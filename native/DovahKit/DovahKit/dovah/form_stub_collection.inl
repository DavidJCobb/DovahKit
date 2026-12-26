#pragma once
#include "./form_stub_collection.h"
#include "./form_stub.h"
#include "./macros/FOR_EACH_SINGLETON_FORM_TYPE.define.h"

namespace dovah {
   inline size_t form_stub_collection::count_all_forms() const noexcept {
      return this->forms.size() + this->id_zero_forms.all.size();
   }
   inline size_t form_stub_collection::count_forms_of_type(form_type ft) const noexcept {
      if ((size_t)ft >= this->forms_by_type.size())
         return 0;
      size_t size = this->forms_by_type[(size_t)ft].size();
      for (auto* stub : this->id_zero_forms.all)
         if (stub->form_type == ft)
            ++size;
      return size;
   }

   template<typename Functor>
      requires std::is_invocable_v<Functor, const form_stub&>
   void form_stub_collection::for_each_form(Functor&& functor) const {
      for (const auto& pair : this->forms) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.all) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
   //
   template<typename Functor>
      requires std::is_invocable_v<Functor, form_stub&>
   void form_stub_collection::for_each_form(Functor&& functor) {
      for (const auto& pair : this->forms) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.all) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
         
   template<typename Functor>
      requires std::is_invocable_v<Functor, const form_stub&>
   void form_stub_collection::for_each_form_of_type(form_type ft, Functor&& functor) const {
      if ((size_t)ft >= this->forms_by_type.size())
         return;
      auto& map = this->forms_by_type[(size_t)ft];
      for (const auto& pair : map) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.all) {
         if (stub->form_type != ft)
            continue;
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
   //
   template<typename Functor>
      requires std::is_invocable_v<Functor, form_stub&>
   void form_stub_collection::for_each_form_of_type(form_type ft, Functor&& functor) {
      if ((size_t)ft >= this->forms_by_type.size())
         return;
      auto& map = this->forms_by_type[(size_t)ft];
      for (const auto& pair : map) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.all) {
         if (stub->form_type != ft)
            continue;
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }

   template<typename Functor>
      requires std::is_invocable_v<Functor, const form_stub&>
   void form_stub_collection::for_each_active_file_form(Functor&& functor) const {
      for (const auto& pair : this->active_file_forms) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.active) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
   //
   template<typename Functor>
      requires std::is_invocable_v<Functor, form_stub&>
   void form_stub_collection::for_each_active_file_form(Functor&& functor) {
      for (const auto& pair : this->active_file_forms) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.active) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
         
   template<typename Functor>
      requires std::is_invocable_v<Functor, const form_stub&>
   void form_stub_collection::for_each_active_file_form_of_type(form_type ft, Functor&& functor) const {
      if ((size_t)ft >= this->active_file_forms_by_type.size())
         return;
      auto& map = this->active_file_forms_by_type[(size_t)ft];
      for (const auto& pair : map) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.active) {
         if (stub->form_type != ft)
            continue;
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, const form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
   //
   template<typename Functor>
      requires std::is_invocable_v<Functor, form_stub&>
   void form_stub_collection::for_each_active_file_form_of_type(form_type ft, Functor&& functor) {
      if ((size_t)ft >= this->active_file_forms_by_type.size())
         return;
      auto& map = this->active_file_forms_by_type[(size_t)ft];
      for (const auto& pair : map) {
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*pair.second);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*pair.second);
         }
      }
      for (auto* stub : this->id_zero_forms.active) {
         if (stub->form_type != ft)
            continue;
         if constexpr (std::is_invocable_r_v<lu::foreach_lambda_result, Functor, form_stub&>) {
            auto result = functor(*stub);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            functor(*stub);
         }
      }
   }
   
   inline const form_stub* form_stub_collection::get_form_by_id(bare_form_id form_id, bool ignore_none_stubs) const {
      if (form_id == 0)
         return nullptr;
      auto& map = this->forms;
      auto  it  = map.find(form_id);
      if (it == map.end())
         return nullptr;
      if (ignore_none_stubs)
         if (it->second->is_none_stub())
            return nullptr;
      return it->second;
   }
   inline form_stub* form_stub_collection::get_form_by_id(bare_form_id form_id, bool ignore_none_stubs) {
      return const_cast<form_stub*>(std::as_const(*this).get_form_by_id(form_id, ignore_none_stubs));
   }
   inline const form_stub* form_stub_collection::get_form_by_id(bare_form_id form_id, form_type ft, bool ignore_none_stubs) const {
      if (form_id == 0)
         return nullptr;
      if ((size_t)ft >= this->forms_by_type.size()) [[unlikely]]
         return nullptr;
      auto& map = this->forms_by_type[(size_t)ft];
      auto  it  = map.find(form_id);
      if (it == map.end())
         return nullptr;
      if (ignore_none_stubs)
         if (it->second->is_none_stub())
            return nullptr;
      return it->second;
   }
   inline form_stub* form_stub_collection::get_form_by_id(bare_form_id form_id, form_type ft, bool ignore_none_stubs) {
      return const_cast<form_stub*>(std::as_const(*this).get_form_by_id(form_id, ft, ignore_none_stubs));
   }

   constexpr form_type form_stub_collection::was_form_id_ever_used_by_singleton(bare_form_id id) const noexcept {
      form_type result = form_type::none;

      auto _check = [id, &result](form_type ft, const singleton_form_id_ledger& ledger) {
         if (result != form_type::none)
            return;
         for (auto& entry : ledger.entries) {
            if (entry.second == id) {
               result = ft;
               return;
            }
         }
      };

      #define X(_name_, ...) \
         _check(form_type::_name_, this->_singleton_form_id_ledgers._name_);
      DOVAH_FOR_EACH_SINGLETON_FORM_TYPE(X)

      return result;
   }
}

#include "./macros/FOR_EACH_SINGLETON_FORM_TYPE.undef.h"