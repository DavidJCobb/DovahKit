#pragma once
namespace dovah {
   namespace tes_file_writing {
      class file_writer;
   }
   class form_deletion_request;
   class form_stub;
   struct form_stub_addenda;
}

namespace dovah::form_stub_addendum_types::passkeys {
   class reorder_children_after_load {
      friend dovah::form_deletion_request;
      friend dovah::form_stub;
      friend dovah::form_stub_addenda;
      private:
         constexpr reorder_children_after_load() {}
   };

   class reorder_children_during_save {
      friend dovah::tes_file_writing::file_writer;
      private:
         constexpr reorder_children_during_save() {}
   };
}