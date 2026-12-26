#pragma once
#include <utility> // std::pair, std::unreachable
#include <vector>
#include "./bare_form_id.h"
#include "../form_type.h"
namespace dovah::tes {
   class file;
}

namespace dovah {
   struct singleton_form_id_ledger {
      using entry_type = std::pair<const tes::file*, bare_form_id>;

      std::vector<entry_type> entries;

      // Used when loading a new record for a singleton form.
      void track(const tes::file&, bare_form_id);

      // Used when renumbering a singleton form as an editing operation or a save operation.
      void replace(const tes::file& active_file, bare_form_id);
   };

   struct singleton_form_id_ledger_collection {
      singleton_form_id_ledger default_object_manager;
      singleton_form_id_ledger navmesh_info_map;

      constexpr singleton_form_id_ledger& by_type(form_type ft) {
         switch (ft) {
            case form_type::default_object_manager: return this->default_object_manager;
            case form_type::navmesh_info_map:       return this->navmesh_info_map;
         }
         std::unreachable();
      }
   };
}