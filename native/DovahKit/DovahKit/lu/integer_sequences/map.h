#pragma once
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"

namespace lu::integer_sequences {
   template<concepts::instantiation_of_std_integer_sequence Sequence, template<auto> typename Map>
   struct _map_impl;

   template<typename ValueType, template<auto> typename Map, ValueType FirstV, ValueType... V>
   struct _map_impl<std::integer_sequence<ValueType, FirstV, V...>, Map> {
      using mapped_value_type = std::decay_t<decltype(Map<FirstV>::value)>;

      using type = std::integer_sequence<mapped_value_type, Map<FirstV>::value, Map<V>::value...>;
   };

   template<typename ValueType, template<auto> typename Map>
   struct _map_impl<std::integer_sequence<ValueType>, Map> {
      using mapped_value_type = std::decay_t<decltype(Map<ValueType{}>::value)>;

      using type = std::integer_sequence<mapped_value_type>;
   };

   template<concepts::instantiation_of_std_integer_sequence Sequence, template<auto> typename Map>
   using map = _map_impl<Sequence, Map>::type;
}