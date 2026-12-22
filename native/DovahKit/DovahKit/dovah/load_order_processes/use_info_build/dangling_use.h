#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
#include "../../types/bare_form_id.h"
namespace dovah {
   class form_stub;
}

namespace dovah::load_order_processes::use_info_build {
   struct dangling_use {
      uint32_t     flags    = 0;
      bare_form_id form_id  = 0;
      uint32_t     refcount = 0;
   };

   // map of users to used. subclass used solely so we can forward-declare this stuff.
   class dangling_uses_map : public std::unordered_map<form_stub*, std::vector<dangling_use>> {
      public:
         using std::unordered_map<form_stub*, std::vector<dangling_use>>::unordered_map;
   };
}