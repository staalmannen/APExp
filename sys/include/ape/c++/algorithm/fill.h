// ***************************************************************************
// * APExp addition to the Paragon Portable STL.
// *
// * Project="APExp" File="fill.h"
// *
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_FILL_H
#define PSTL_FILL_H

namespace std {

/**
 * @brief Assigns the given value to every element of [first, last).
 *
 * The library had `fill_n' and not `fill'; `cxxapp-host.sh re2c'
 * counted 11 uses of the range form.  *It is not written in terms of
 * `fill_n'* -- that would need `distance', which for a forward
 * iterator is a second pass over the range for no gain.
 *
 * @tparam t_forward_iterator Type of the iterators.
 * @tparam t_type Type of the value.
 * @param first Beginning of the range.
 * @param last One past the end of the range.
 * @param value The value to assign.
 */
template<class t_forward_iterator, class t_type>
inline static void fill(t_forward_iterator first, t_forward_iterator last, t_type const &value) {
  for (; first != last; static_cast<void>(++first)) {
    *first = value;
  }
}

} // namespace std

#endif // PSTL_FILL_H
