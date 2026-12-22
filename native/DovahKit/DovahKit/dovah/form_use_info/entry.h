#pragma once
#include <cstdint>
#include "./entry_flag_underlying_type.h"

namespace dovah::form_use_info {
   struct entry {
      public:
         uint32_t refcount = 0;
         entry_flag_underlying_type flags = 0;
   };
}