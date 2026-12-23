// ***************************************************************************
// * APExp addition to the Paragon Portable STL.
// *
// * Project="APExp" File="for_each.h"
// *
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_FOR_EACH_H
#define PSTL_FOR_EACH_H

#include "../utility/general/move.h"

namespace std {

/**
 * @brief Applies a function to every element of [first, last).
 *
 * 55 uses in re2c, the second largest gap `cxxapp-host.sh' reported
 * after `pair'.
 *
 * **It returns the function, by move**, which is the standard's rule
 * and not decoration: a stateful functor -- a counter, an
 * accumulator -- is useless otherwise, and that is most of what
 * `for_each' is for in code that predates lambdas capturing by
 * reference.  *Returning `void' would compile every call site in re2c
 * and silently lose the result at the ones that read it.*
 *
 * @tparam t_input_iterator Type of the iterators.
 * @tparam t_function Type of the function object.
 * @param first Beginning of the range.
 * @param last One past the end of the range.
 * @param func The function object.
 * @return The function object, after the last application.
 */
template<class t_input_iterator, class t_function>
inline static t_function for_each(t_input_iterator first, t_input_iterator last, t_function func) {
  for (; first != last; static_cast<void>(++first)) {
    func(*first);
  }
  return ::std::move(func);
}

} // namespace std

#endif // PSTL_FOR_EACH_H
