#pragma once
#include <cstdint>
namespace dovah::tes_file_reading {
   class file_loader;
}

namespace dovah::form_stub_pieces {
   struct source_record {
      public:
         tes_file_reading::file_loader* source_file = nullptr;
         uint32_t file_offset = 0;
         uint32_t flags       = 0;

      public:
         constexpr operator bool() const noexcept { return this->source_file != nullptr; }
   };
}