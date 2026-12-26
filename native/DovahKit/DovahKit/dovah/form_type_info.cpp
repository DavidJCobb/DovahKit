#include "./form_type_info.h"
#include "./macros/FOR_EACH_SINGLETON_FORM_TYPE.define.h"

static constexpr bool _form_type_is_singleton(dovah::form_type ft) {
   using namespace dovah;
   return (form_type_info::lookup(ft).flags & form_type_info::flag::is_singleton);
}
static_assert(
   []() -> bool {
      using namespace dovah;

      std::array<bool, dovah::form_types.size()> list_of_is_singleton = {};

      #define X(_name_, ...) \
         if (_form_type_is_singleton(form_type::_name_))  \
            list_of_is_singleton[(size_t)form_type::_name_] = true;
      DOVAH_FOR_EACH_SINGLETON_FORM_TYPE(X);

      for (size_t i = 0; i < form_types.size(); ++i) {
         bool this_is_singleton = _form_type_is_singleton((form_type)i);
         if (this_is_singleton != list_of_is_singleton[i])
            return false;
      }

      return true;
   }(),
   "Make sure that `DOVAH_FOR_EACH_SINGLETON_FORM_TYPE` lists all singleton `form_type` constant names."
);

#include "./macros/FOR_EACH_SINGLETON_FORM_TYPE.undef.h"