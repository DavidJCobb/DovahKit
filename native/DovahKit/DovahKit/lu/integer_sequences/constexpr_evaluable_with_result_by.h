#pragma once
#include <type_traits>
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include "../utils/is_constexpr_friendly.h"

namespace lu::integer_sequences {
   namespace impl {
      template<typename Sequence, typename ReturnType, const auto Callable>
      struct _constexpr_evaluable_with_result_by : std::false_type {};

      template<typename ReturnType, const auto Callable, typename ValueType, ValueType... Values>
         requires requires(ValueType v) {
            { Callable(v) } -> std::convertible_to<ReturnType>;
         }
      struct _constexpr_evaluable_with_result_by<std::integer_sequence<ValueType, Values...>, ReturnType, Callable> {
         static constexpr const bool value = (lu::utils::is_constexpr_friendly([]() { ReturnType t = Callable(Values); }) && ...);
      };
   }

   // Test that all elements of a given integer sequence can be passed to a given callable.
   template<typename Sequence, typename ReturnType, const auto Callable>
   concept constexpr_evaluable_with_result_by = impl::_constexpr_evaluable_with_result_by<Sequence, ReturnType, Callable>::value;
}
