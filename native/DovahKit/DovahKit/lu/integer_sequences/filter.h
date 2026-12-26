#pragma once
#include <type_traits>
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include "./concat.h"

namespace lu::integer_sequences {
   #pragma region impl
      template<concepts::instantiation_of_std_integer_sequence Sequence, template<auto> typename Filter>
      struct _filter_impl;

      template<typename ValueType, template<auto> typename Filter, ValueType... Values>
         requires (sizeof...(Values) > 0)
      struct _filter_impl<std::integer_sequence<ValueType, Values...>, Filter> {
         template<ValueType V>
         using filter_single = std::conditional_t<
            Filter<V>::value,
            std::integer_sequence<ValueType, V>,
            std::integer_sequence<ValueType>
         >;

         using type = concat<filter_single<Values>...>;
      };

      template<typename ValueType, template<auto> typename Filter>
      struct _filter_impl<std::integer_sequence<ValueType>, Filter> {
         using type = std::integer_sequence<ValueType>;
      };
   #pragma endregion

   template<concepts::instantiation_of_std_integer_sequence Sequence, template<auto> typename Filter>
   using filter = _filter_impl<Sequence, Filter>::type;
}
