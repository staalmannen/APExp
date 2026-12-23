// ***************************************************************************
// * Copyright (c) 2024-2025 Paragon Software Group
// *
// * Project="Paragon Portable STL" File="piecewise_construct.h"
// * 
// * This program and the accompanying materials are made available under the
// * terms of the MIT License which is available at
// * https://opensource.org/licenses/MIT.
// * 
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_PIECEWISE_CONSTRUCT_H
#define PSTL_PIECEWISE_CONSTRUCT_H

namespace std {

/**
 * @brief piecewise_construct_t is an empty class tag type used to disambiguate between different functions that take
 * two tuple arguments.
 *
 */
struct piecewise_construct_t {
  explicit piecewise_construct_t() = default;
};

/**
 * @brief The tag object itself.
 *
 * ***THE TYPE WAS HERE AND THE OBJECT WAS NOT.***  Nothing inside the
 * library needed it -- `map::try_emplace' names the TYPE and
 * constructs its own `piecewise_construct_t{}' -- so the tag a
 * PROGRAM writes, `std::pair<A, B>(std::piecewise_construct, ...)',
 * did not exist.  *The declares-the-type-and-not-the-name family, for
 * the third time in this round* after `<sstream>' giving
 * `basic_string' without `std::string' and `integral_constant' having
 * the call operator without `::value'.
 *
 * `constexpr' and not `inline constexpr': this library is C++14, where
 * an inline variable is not available, so it is one object per
 * translation unit with internal linkage -- which is what C++14's own
 * `<utility>' did and is why the standard made it `inline' in C++17.
 */
constexpr piecewise_construct_t piecewise_construct{};

} // namespace std

#endif // PSTL_PIECEWISE_CONSTRUCT_H
