#pragma once
#include "../base_file_parse_warning.h"
namespace dovah {
   class form_stub;
}

#include "dovah/notices/_boilerplate/base_warning.define.h"
namespace dovah::notices::file_parse_warnings {
   class form_has_form_id_zero final : public base_file_parse_warning {
      public:
         DEFINE_NOTICE_BOILERPLATE;
      public:
         constexpr form_has_form_id_zero(
            const std::string& filename,
            form_stub& form
         ) :
            base_file_parse_warning(filename),
            form(form)
         {}

         form_stub& form;
   };
}
#include "dovah/notices/_boilerplate/base_warning.undef.h"