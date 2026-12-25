#pragma once
#include "./form_stub.h"

namespace dovah {
   #pragma region Source records
      constexpr form_stub::source_record* form_stub::_get_source_record_info(int16_t i) noexcept {
         return const_cast<source_record*>(std::as_const(*this).get_source_record_info(i));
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

      constexpr bool form_stub::source_files_include(const owner_file_t* f) const noexcept {
         if (!this->has_multiple_source_records())
            return this->_source_record.source_file == f;
         auto size = this->_source_records.count;
         for (uint16_t i = 0; i < size; ++i)
            if (this->_source_records.entries[i].source_file == f)
               return true;
         return false;
      }
      constexpr bool form_stub::has_any_source_records() const noexcept {
         if (!this->has_multiple_source_records())
            return this->_source_record;
         return this->_source_records.entries != nullptr;
      }
      constexpr bool form_stub::has_multiple_source_records() const noexcept {
         return this->flags & flag::has_multiple_source_records;
      }
      constexpr int16_t form_stub::source_record_count() const noexcept {
         if (!this->has_multiple_source_records()) {
            if (!this->_source_record)
               return 0;
            return 1;
         }
         return this->_source_records.count;
      }
      constexpr form_stub::owner_file_t* form_stub::get_nth_source_record_file(int16_t i) const noexcept {
         if (auto* data = this->get_source_record_info(i))
            return data->source_file;
         return nullptr;
      }
   #pragma endregion

   constexpr bool form_stub::is_deleted() const noexcept {
      return this->test_record_flags(tes_file_record_header::flag::deleted);
   };
   constexpr bool form_stub::is_edited() const noexcept {
      return (bool)(this->flags & flag::is_edited);
   }
   constexpr bool form_stub::is_hardcoded() const noexcept {
      return (bool)(this->flags & flag::is_hardcoded);
   }

   #pragma region Record flag functions
      constexpr uint32_t form_stub::get_record_flags() const noexcept {
         auto* info = this->get_source_record_info();
         if (!info)
            return 0;
         return info->flags;
      }
      constexpr bool form_stub::test_record_flags(uint32_t mask) const noexcept {
         return this->test_record_flags_for_file(mask, -1);
      }
      constexpr bool form_stub::test_record_flags_for_file(uint32_t mask, int16_t file_index) const noexcept {
         auto* info = this->get_source_record_info(file_index);
         if (!info)
            return false;
         return (info->flags & mask) == mask;
      }
   #pragma endregion
}