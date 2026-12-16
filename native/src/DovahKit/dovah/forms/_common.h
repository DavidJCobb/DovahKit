#pragma once
#include "../form_id_t.h"
#include "../form_reference_t.h"
#include "../localized_strings.h"

namespace dovah {
   class file_load_order;
   class form_stub;
   class form_stub_use_info_builder;
   namespace load_order_interfaces {
      class form_load;
      class form_save;
   }
   namespace tes_file_reading {
      class record;
      class subrecord;
   }
   namespace tes_file_writing {
      class record;
      class subrecord;
   }

   using tes_record_reader    = tes_file_reading::record;
   using tes_subrecord_reader = tes_file_reading::subrecord;

   using tes_record_writer    = tes_file_writing::record;
   using tes_subrecord_writer = tes_file_writing::subrecord;
}