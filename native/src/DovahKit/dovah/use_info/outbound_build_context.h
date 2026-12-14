#pragma once
namespace dovah::tes_file_reading {
   class threaded_load_order_use_info_builder;
}

namespace dovah::use_info {
   struct outbound_build_context {
      dovah::tes_file_reading::threaded_load_order_use_info_builder& worker;
   };
}