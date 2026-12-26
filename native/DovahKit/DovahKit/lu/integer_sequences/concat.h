#pragma once
#include "../concepts/instantiation_of/std_integer_sequence.h"
#include <tuple>
#include <utility>

namespace lu::integer_sequences {
   namespace impl::_concat {
      template<typename, typename>
      struct two;
      //
      template<typename T, T... A, T... B>
      struct two<std::integer_sequence<T, A...>, std::integer_sequence<T, B...>> {
         using type = std::integer_sequence<T, A..., B...>;
      };
      template<typename T>
      struct two<std::integer_sequence<T>, std::integer_sequence<T>> {
         using type = std::integer_sequence<T>;
      };
      template<typename T, T... V>
      struct two<std::integer_sequence<T, V...>, std::integer_sequence<T>> {
         using type = std::integer_sequence<T, V...>;
      };
      template<typename T, T... V>
      struct two<std::integer_sequence<T>, std::integer_sequence<T, V...>> {
         using type = std::integer_sequence<T, V...>;
      };

      template<concepts::instantiation_of_std_integer_sequence... Sequences>
         requires (sizeof...(Sequences) > 0)
      struct arbitrary;

      template<concepts::instantiation_of_std_integer_sequence Sequence>
      struct arbitrary<Sequence> {
         using type = Sequence;
      };

      template<concepts::instantiation_of_std_integer_sequence... Sequences>
         requires (sizeof...(Sequences) > 1)
      struct arbitrary<Sequences...> {
         static constexpr auto count = sizeof...(Sequences);

         using all_sequences = std::tuple<Sequences...>;

         template<size_t N>
            requires (N < count)
         using nth_sequence = typename std::tuple_element<N, all_sequences>::type;

         // Recursively merge pairs of integer sequences:
         //    a, b, c, d, e, f, g, h
         //    ab, cd, ef, gh
         //    abcd, efgh
         //    abcdefgh

         using half_sequence = std::make_index_sequence<count / 2>;

         template<size_t I>
         using merge_single_pair = two<nth_sequence<I * 2>, nth_sequence<I * 2 + 1>>::type;

         template<typename>
         struct recursive_merge_pairs;

         template<size_t... I>
         struct recursive_merge_pairs<std::index_sequence<I...>> {
            using type = arbitrary<
               merge_single_pair<I>...
            >::type;
         };

         // Handles the case of there being nothing left to merge, and the case of there 
         // being an odd number of tuples to merge (such that there's an odd one out and 
         // merging pairs is not sufficient).
         struct merge_all {
            using type = std::conditional_t<
               count == 1,
               nth_sequence<0>,
               std::conditional_t<
                  (count % 2 == 0),
                  typename recursive_merge_pairs<half_sequence>::type,
                  typename two<typename recursive_merge_pairs<half_sequence>::type, nth_sequence<count - 1>>::type
               >
            >;
         };

         // Final result.
         using type = merge_all::type;
      };
   }

   template<concepts::instantiation_of_std_integer_sequence... Sequences>
      requires (sizeof...(Sequences) > 0)
   using concat = impl::_concat::arbitrary<Sequences...>::type;
}