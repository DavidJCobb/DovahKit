#pragma once
#include "dovah/types/bare_form_id.h"
#include "../base_file_parse_warning.h"
namespace dovah {
   class form_stub;
}

#include "dovah/notices/_boilerplate/base_warning.define.h"
namespace dovah::notices::file_parse_warnings {
   class form_has_multiple_records_in_the_same_file final : public base_file_parse_warning {
      public:
         DEFINE_NOTICE_BOILERPLATE;
      public:
         constexpr form_has_multiple_records_in_the_same_file(
            const std::string& source_filename,
            bare_form_id       record_id,
            form_stub&         form_stub
         ) :
            base_file_parse_warning(source_filename),
            form(form),
            record_id(record_id)
         {}

      public:
         form_stub&   form;
         bare_form_id record_id;
   };
}
#include "dovah/notices/_boilerplate/base_warning.undef.h"