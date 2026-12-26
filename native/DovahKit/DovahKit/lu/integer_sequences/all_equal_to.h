#pragma once
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"

namespace lu::integer_sequences {
   template<concepts::instantiation_of_std_integer_sequence Sequence>
   struct _all_equal_to_impl;
   template<typename ValueType, ValueType... Values>
   struct _all_equal_to_impl<std::integer_sequence<ValueType, Values...>> {
      static constexpr bool exec(auto comparand) {
         return ((Values == comparand) && ...);
      }
   };

   template<concepts::instantiation_of_std_integer_sequence Sequence>
   constexpr bool all_equal_to(auto comparand) {
      return _all_equal_to_impl<Sequence>::exec(comparand);
   }
}