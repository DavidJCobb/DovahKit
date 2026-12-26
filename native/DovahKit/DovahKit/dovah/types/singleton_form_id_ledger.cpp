#include "./singleton_form_id_ledger.h"

namespace dovah {
   void singleton_form_id_ledger::track(const tes::file& file, bare_form_id form_id) {
      this->entries.push_back({ &file, form_id });
   }

   void singleton_form_id_ledger::replace(const tes::file& active_file, bare_form_id form_id) {
      std::erase_if(this->entries, [&active_file](const auto& entry) {
         return entry.first == &active_file;
      });
      this->entries.push_back({ &active_file, form_id });
   }
}

#include "lu/integer_sequences/all_equal_to.h"
#include "lu/integer_sequences/filter_by_callable.h"
#include "lu/integer_sequences/map.h"
#include "lu/utils/is_constexpr_friendly.h"
#include "../form_type_info.h"
struct _verify_all_singletons_are_represented {
   _verify_all_singletons_are_represented() = delete;
   ~_verify_all_singletons_are_represented() = delete;

   template<size_t FormType>
   struct is_form_type_represented {
      static constexpr const bool value = lu::utils::is_constexpr_friendly([]() {
         dovah::singleton_form_id_ledger_collection collection;
         collection.by_type((dovah::form_type)FormType);
      });
   };

   static_assert(
      lu::integer_sequences::all_equal_to<
         lu::integer_sequences::map<
            lu::integer_sequences::filter_by_callable<
               std::make_index_sequence<dovah::form_types.size()>,
               [](size_t I) -> bool {
                  return (bool)(dovah::form_type_info::lookup((dovah::form_type)I).flags & dovah::form_type_info::flag::is_singleton);
               }
            >,
            // Can't replace with `map_by_callable` using a lambda, because the lambda 
            // would receive the form-type (as a `size_t`) as a function argument. It 
            // wants to check if a given expression is constexpr-friendly, but it has 
            // to wrap that expression in another lambda, and it has no way to feed 
            // function arguments into that lambda except by capture; and of course, a 
            // capturing lambda is intrinsically not constexpr-friendly.
            is_form_type_represented
         >
      >(true),
      "Every singleton form type should have a ledger in the ledger collection."
   );
};