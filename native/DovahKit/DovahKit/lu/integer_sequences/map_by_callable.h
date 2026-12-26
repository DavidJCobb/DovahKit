#pragma once
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include "./constexpr_evaluable_by.h"

namespace lu::integer_sequences {
   template<concepts::instantiation_of_std_integer_sequence Sequence, const auto Callable>
      requires constexpr_evaluable_by<Sequence, Callable>
   struct _map_by_callable_impl;

   template<typename ValueType, const auto Callable, ValueType FirstV, ValueType... V>
   struct _map_by_callable_impl<std::integer_sequence<ValueType, FirstV, V...>, Callable> {
      using mapped_value_type = std::invoke_result_t<std::decay_t<decltype(Callable)>, ValueType>;

      using type = std::integer_sequence<mapped_value_type, Callable(FirstV), Callable(V)...>;
   };

   template<typename ValueType, const auto Callable>
   struct _map_by_callable_impl<std::integer_sequence<ValueType>, Callable> {
      using mapped_value_type = std::invoke_result_t<std::decay_t<decltype(Callable)>, ValueType>;

      using type = std::integer_sequence<mapped_value_type>;
   };

   template<concepts::instantiation_of_std_integer_sequence Sequence, const auto Callable>
      requires constexpr_evaluable_by<Sequence, Callable>
   using map_by_callable = _map_by_callable_impl<Sequence, Callable>::type;
}