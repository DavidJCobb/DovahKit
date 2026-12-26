#pragma once
#include <type_traits>
#include <utility>
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include "../utils/is_constexpr_friendly.h"
#include "./concat.h"
#include "./constexpr_evaluable_with_result_by.h"

namespace lu::integer_sequences {
   #pragma region impl
      template<concepts::instantiation_of_std_integer_sequence Sequence, const auto Callable>
         requires constexpr_evaluable_with_result_by<Sequence, bool, Callable>
      struct _filter_by_callable_impl;

      template<typename ValueType, const auto Callable, ValueType... Values>
         requires (sizeof...(Values) > 0)
      struct _filter_by_callable_impl<std::integer_sequence<ValueType, Values...>, Callable> {
         #ifdef __INTELLISENSE__
            static_assert((lu::utils::is_constexpr_friendly([]() { bool x = Callable(Values); }) && ...));
         #endif

         template<ValueType V>
         using filter_single = std::conditional_t<
            Callable(V),
            std::integer_sequence<ValueType, V>,
            std::integer_sequence<ValueType>
         >;

         using type = concat<filter_single<Values>...>;
      };

      template<typename ValueType, const auto Callable>
      struct _filter_by_callable_impl<std::integer_sequence<ValueType>, Callable> {
         using type = std::integer_sequence<ValueType>;
      };
   #pragma endregion

   template<concepts::instantiation_of_std_integer_sequence Sequence, const auto Callable>
   using filter_by_callable = _filter_by_callable_impl<Sequence, Callable>::type;
}
