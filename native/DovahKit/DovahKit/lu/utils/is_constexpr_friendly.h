#pragma once

namespace lu::utils {
   namespace impl {
      template<int> struct is_constexpr_friendly_impl {};
   }

   // Test whether an expression can execute in a constexpr context, by wrapping that 
   // expression in a (non-capturing!) lambda (with no arguments!) and passing that 
   // as an argument to this function.
   template<typename Callable>
   constexpr bool is_constexpr_friendly(Callable) {
      return requires {
         typename impl::is_constexpr_friendly_impl<(Callable{}(), 1)>;
      };
   }
}