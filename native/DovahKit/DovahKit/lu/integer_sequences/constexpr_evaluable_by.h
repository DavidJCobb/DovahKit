#pragma once
#include <type_traits>
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include "../utils/is_constexpr_friendly.h"

namespace lu::integer_sequences {
   namespace impl {
      template<typename Sequence, const auto Callable>
      struct _constexpr_evaluable_by : std::false_type {};

      template<const auto Callable, typename ValueType, ValueType... Values>
         requires requires(ValueType v) {
            { Callable(v) };
         }
      struct _constexpr_evaluable_by<std::integer_sequence<ValueType, Values...>, Callable> {
         static constexpr const bool value = (lu::utils::is_constexpr_friendly([]() { Callable(Values); }) && ...);
      };
   }

   // Test that all elements of a given integer sequence can be passed to a given callable.
   template<typename Sequence, const auto Callable>
   concept constexpr_evaluable_by = impl::_constexpr_evaluable_by<Sequence, Callable>::value;
}
