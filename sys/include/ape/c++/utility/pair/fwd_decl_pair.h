// ***************************************************************************
// * APExp addition to the Paragon Portable STL.
// *
// * Project="APExp" File="fwd_decl_pair.h"
// *
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_FWD_DECL_PAIR_H
#define PSTL_FWD_DECL_PAIR_H

namespace std {

/**
 * @brief Forward declaration of pair.
 *
 * Separate from `pair.h' for the reason `fwd_decl_tuple.h' is separate
 * from `tuple.h': `tuple_size' and `tuple_element' must be able to
 * NAME the type in order to be specialised for it, and they are
 * included by the type's own header.
 */
template<class t_type1, class t_type2> class pair;

} // namespace std

#endif // PSTL_FWD_DECL_PAIR_H
