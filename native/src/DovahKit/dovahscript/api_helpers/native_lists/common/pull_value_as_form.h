#pragma once
#include "helpers/lua/error.h"
#include "lua.h"
#include "dovahscript/api_helpers/fail_if_form_cannot_be_used.h"
#include "dovahscript/pull_native_object.h"
#include "dovahscript/wrapper.h"
#include "dovahscript/wrappers/form/form.h"

namespace dovahscript::api_helpers::native_lists::common {
   inline dovah::form_stub* pull_value_as_form(lua_State* L, int argpos) {
      if (lua_isnoneornil(L, argpos))
         return nullptr;
      auto* wrapper = wrapper_from_stack<wrappers::form>(L, argpos);
      if (!wrapper || !wrapper->stub)
         cobb::lua::error(L, "expected a form or nil");
      api_helpers::fail_if_form_cannot_be_used(L, wrapper->stub); // TODO: this will also cause `index_of` to error; native-lists need changes to fix that
      return wrapper->stub;
   }
}