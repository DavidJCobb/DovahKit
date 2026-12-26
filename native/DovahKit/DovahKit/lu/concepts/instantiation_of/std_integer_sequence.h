#pragma once
#include "../../type_traits/is_std_integer_sequence.h"

namespace lu::concepts {
   template<typename T>
   concept instantiation_of_std_integer_sequence = is_std_integer_sequence_v<T>;
}