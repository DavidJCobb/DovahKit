#pragma once
#include <cassert>
#include <vector>
#include "dovah/_passkeys/add_form_stub_source_file.h"
#include "dovah/form_stub.h"
#include "dovah/form_stub_collection.h"
#include "dovah/form_type.h"
#include "dovah/load_order_processes/use_info_build/dangling_use.h"

namespace dovah::impl::_form_stub_collection {
   //
   // This is in its own file so that `form_stub::_add_source_file` can be friends with it, but 
   // not with the entire `form_stub_collection`.
   //
   inline void create_none_stubs(form_stub_collection& self, tes::file& none_stubs_file, load_order_processes::use_info_build::dangling_uses_map& dangling_uses) {
      for (const auto& [user_stub, uses] : dangling_uses) {
         assert(!!user_stub);
         for (const auto& use : uses) {
            auto       used_id   = use.form_id;
            form_stub* used_stub = self.get_form_by_id(used_id);
            if (used_stub) {
               assert(used_stub->is_none_stub() && "Somehow, the use of a non-none-stub has been tracked as a dangling use?!");
            } else {
               used_stub = new form_stub;
               used_stub->form_id   = used_id;
               used_stub->form_type = form_type::none;
               used_stub->_add_source_record({}, none_stubs_file, 0, use.flags);
               //
               assert(used_id != 0 && "How do we have a dangling use of an ID-zero form?!");
               self.forms_by_type[form_type::none][used_id] = used_stub;
               self.forms[used_id] = used_stub;
            }
            auto& outbound_use = user_stub->outbound[used_stub];
            outbound_use.flags    = use.flags;
            outbound_use.refcount = use.refcount;
         }
      }
      dangling_uses.clear();
   }
}