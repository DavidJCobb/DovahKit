#pragma once
#include <type_traits>
#include <utility>

namespace lu {
   template<typename T>
   struct is_std_integer_sequence : public std::false_type {};

   template<typename ValueType, ValueType... V>
   struct is_std_integer_sequence<std::integer_sequence<ValueType, V...>> : public std::true_type {};

   template<typename T>
   static constexpr const bool is_std_integer_sequence_v = is_std_integer_sequence<T>::value;
}