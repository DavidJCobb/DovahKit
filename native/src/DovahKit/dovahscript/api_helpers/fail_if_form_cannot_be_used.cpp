#include "./fail_if_form_cannot_be_used.h"
#include "dovah/form_stub.h"
#include "editor/helpers/form_identifiers_to_string.h"
#include "helpers/lua/error.h"

namespace dovahscript::api_helpers {
   extern void fail_if_form_cannot_be_used(lua_State* L, const dovah::form_stub* stub) {
      if (!stub)
         return;
      if (stub->formID == 0) {
         auto str = editor_helpers::form_identifiers_to_string(stub);
         cobb::lua::error(L, "Form %1 has form ID zero and therefore cannot be used by another form.", str.toStdString());
      }
   }
}