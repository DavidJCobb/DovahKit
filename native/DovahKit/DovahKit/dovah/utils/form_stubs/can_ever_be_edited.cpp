#include "./can_ever_be_edited.h"
#include "dovah/facts/form_ids/hardcoded.h"
#include "dovah/form_stub.h"
#include "dovah/form_type.h"
#include "dovah/form_type_info.h"
#include "./is_defined_in_active_file.h"

namespace dovah::utils::form_stubs {
   extern bool can_ever_be_edited(const form_stub& stub) {
      //
      // None-type stubs represent either bare TESForms used internally by the engine 
      // (e.g. the PapyrusPersistenceForm) or none-stubs. Neither of these can be saved 
      // to a file.
      //
      if (stub.form_type == form_type::none)
         return false;

      //
      // PlayerRef can't be edited. The player isn't part of any parent cell (and isn't 
      // supposed to be) within data files; ergo there's no parent CELL record to write 
      // their ACHR record to; ergo even if you were to make changes to the player, we 
      // would never save them. (And then we'd detect that the player ref wasn't saved, 
      // and try and fail to delete it, and then the editor would realize that it's in 
      // an inconsistent state and bail out.)
      //
      if (stub.form_id == facts::form_ids::hardcoded::PlayerRef)
         return false;

      if (stub.form_id == 0) {
         //
         // ID-zero forms can only be edited by the active file if they are singleton 
         // forms, or if they were originally defined in the active file. Non-singleton 
         // ID-zero forms can't be overridden.
         //
         bool is_singleton = form_type_info::lookup(stub.form_type).flags & form_type_info::flag::is_singleton;
         if (!is_singleton)
            if (!is_defined_in_active_file(stub))
               return false;
      }

      return true;
   }
}