#pragma once
#include "./form_stub.h"
#include "lu/foreach_lambda_result.h"
#include "./tes/record_flags.h"
#include "./form_data_pointer.h"

namespace dovah {
   constexpr bool form_stub::is_deleted() const noexcept {
      return this->test_record_flags((uint32_t)1 << (uint32_t)tes::record_flag::deleted);
   };
   constexpr bool form_stub::is_edited() const noexcept {
      return this->flags.has_all_of<flag::is_edited>();
   }
   constexpr bool form_stub::is_hardcoded() const noexcept {
      return this->flags.has_all_of<flag::is_hardcoded>();
   }

   template<template<typename> typename FormDataTemplate>
   form_data_pointer<FormDataTemplate> form_stub::load_as_type() {
      using pointer_type = form_data_pointer<FormDataTemplate>;
      if (this->form_type == pointer_type::form_type) {
         return pointer_type(this->load());
      }
      return {};
   }

   #pragma region Record flag functions
      constexpr uint32_t form_stub::get_record_flags() const noexcept {
         auto* info = this->get_source_record_info();
         if (!info)
            return 0;
         return info->record_flags;
      }
      constexpr bool form_stub::test_record_flags(uint32_t mask) const noexcept {
         auto* info = this->get_source_record_info(-1);
         if (!info)
            return false;
         return (info->record_flags & mask) == mask;
      }
   #pragma endregion
   #pragma region Source record member functions
      constexpr tes::file* form_stub::get_nth_source_record_file(int16_t i) const noexcept {
         auto* data = this->get_source_record_info(i);
         if (data)
            return data->source_file;
         return nullptr;
      }
      constexpr uint32_t form_stub::get_record_offset(int16_t file_index) const noexcept {
         auto* data = this->get_source_record_info(file_index);
         if (data)
            return data->record_offset;
         return 0;
      }
      constexpr const form_stub::source_record* form_stub::get_source_record_info(int16_t i) const noexcept {
         if (!this->has_multiple_source_records()) {
            if (i != 0 && i != -1)
               return nullptr;
            return const_cast<source_record*>(&this->_source_record);
         }
         if (i < 0)
            i += this->_source_records.count;
         if (i >= this->_source_records.count)
            return nullptr;
         return &this->_source_records.entries[i];
      }
      constexpr bool form_stub::has_any_source_records() const noexcept {
         if (!this->has_multiple_source_records())
            return this->_source_record;
         return this->_source_records.entries != nullptr;
      }
      constexpr bool form_stub::has_multiple_source_records() const noexcept {
         return this->flags.has_all_of<flag::has_multiple_source_records>();
      }
      constexpr bool form_stub::source_files_include(const tes::file& f) const noexcept {
         if (!this->has_multiple_source_records())
            return this->_source_record.source_file == &f;
         auto size = this->_source_records.count;
         for (uint16_t i = 0; i < size; ++i)
            if (this->_source_records.entries[i].source_file == &f)
               return true;
         return false;
      }
      constexpr int16_t form_stub::source_record_count() const noexcept {
         if (!this->has_multiple_source_records()) {
            if (!this->_source_record)
               return 0;
            return 1;
         }
         return this->_source_records.count;
      }
   #pragma endregion

   template<typename Callable, std::same_as<tes::file_view> FileView>
      requires requires(Callable&& callable, tes::record_view& record, load_order_interfaces::form_load& intfc) {
         { callable(record, intfc) };
      }
   void form_stub::for_each_source_record(Callable&& callable) {
      constexpr const bool can_stop_early =
         // if `Callable` has a non-static member `operator()`:
         std::is_invocable_r_v<lu::foreach_lambda_result, Callable, Callable&, tes::record_view&, load_order_interfaces::form_load&> ||
         // if `Callable` is a free function:
         std::is_invocable_r_v<lu::foreach_lambda_result, Callable, tes::record_view&, load_order_interfaces::form_load&>
      ;

      load_order_interfaces::form_load intfc{ *this };

      if (!this->has_multiple_source_records()) {
         intfc.is_winning_record = true;
         if (this->_source_record.record_offset != 0) {
            FileView view = _open_record(*this->_source_record.source_file, this->_source_record.record_offset);
            callable(view.subviews.record, intfc);
         }
         return;
      }
      for (uint16_t i = 0; i < this->_source_records.count; ++i) {
         const auto& info = this->_source_records.entries[i];
         if (info.record_offset == 0) // dummy file
            continue;
         intfc.is_winning_record = i == this->_source_records.count - 1;
         intfc.is_partial_record = info.record_flags & ((uint32_t)1 << (size_t)tes::record_flag::partial);
         if (i == 0) {
            intfc.is_partial_record = false;
         } else {
            intfc.last_record_flags = this->_source_records.entries[i - 1].record_flags;
         }
         FileView file_view = _open_record(*info.source_file, info.record_offset);
         if constexpr (can_stop_early) {
            auto result = callable(file_view.subviews.record, intfc);
            if (result == lu::foreach_lambda_result::stop)
               break;
         } else {
            callable(file_view.subviews.record, intfc);
         }
      }
   }

   constexpr const std::span<const localization::use_node* const> form_stub::get_string_uses() const noexcept {
      if (!this->_string_use_info)
         return {};
      const auto& list = *this->_string_use_info.get();
      if (list.empty())
         return {};
      return { list.begin(), list.size() };
   }
}