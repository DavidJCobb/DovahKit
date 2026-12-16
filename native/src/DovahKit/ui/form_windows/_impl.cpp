#include "./_impl.h"
#include "dovah/files/file_load_order.h"
#include "dovah/form_stub.h"
#include "dovah/form_types.h"

namespace FormEditDialog_impl {
   extern bool is_form_mutable(const dovah::form_stub* stub) {
      if (!stub)
         return false;
      if (stub->formID != 0)
         return true;
      if (dovah::form_type_info::lookup(stub->form_type).flags & dovah::form_type_info::flag::is_singleton)
         return true;
      if (stub->get_owning_load_order().is_defined_in_active_file(*stub))
         return true;
      return false;
   }
}