#pragma once
#include <version>
#include "../../form_stub.h"

namespace dovah::form_stub_helpers {
   #if __cpp_lib_constexpr_map >= 202502L
      constexpr
   #else
      inline
   #endif
   bool is_used_by(const form_stub& used, const form_stub& user) {
      if (used.inbound.size() < user.outbound.size()) {
         return used.inbound.contains(const_cast<form_stub*>(&user));
      } else {
         return user.outbound.contains(const_cast<form_stub*>(&used));
      }
      return false;
   }
}