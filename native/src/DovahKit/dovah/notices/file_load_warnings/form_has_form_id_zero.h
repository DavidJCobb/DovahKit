#pragma once
#include "../base_file_load_warning.h"
namespace dovah {
   class form_stub;
}

#include "../_util.define.h"
namespace dovah::notices::file_load_warnings {
   class form_has_form_id_zero final : public base_file_load_warning {
      public:
         MAKE_CLONE_OVERLOAD;

      public:
         constexpr form_has_form_id_zero(form_stub& s) : stub(s) {}

         form_stub& stub;
   };
}
#include "../_util.undef.h"