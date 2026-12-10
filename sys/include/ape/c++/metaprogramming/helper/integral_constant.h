// ***************************************************************************
// * Copyright (c) 2024-2025 Paragon Software Group
// *
// * Project="Paragon Portable STL" File="integral_constant.h"
// * 
// * This program and the accompanying materials are made available under the
// * terms of the MIT License which is available at
// * https://opensource.org/licenses/MIT.
// * 
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_INTEGRAL_CONSTANT_H
#define PSTL_INTEGRAL_CONSTANT_H

namespace std {

/**
 * @brief The metaprogramming constant value class.
 *
 * @tparam t_type The type of value.
 * @tparam t_value The current constant value.
 */
template<class t_type, t_type t_value> class integral_constant final {
public:
  /**
   * @brief The type of value.
   *
   */
  using value_type = t_type;
  /**
   * @brief The metaprogramming constant value class.
   *
   */
  using type       = integral_constant<t_type, t_value>;
  /**
   * @brief The constant, under the name the standard gives it.
   *
   * ***THE LIBRARY SPELLS THIS `integral_constant<...>{}()' AND
   * PROGRAMS SPELL IT `::value'.***  Both are in C++11; only the call
   * form was here, so `std::is_same<A, B>::value' -- which is what
   * anyone writes -- answered `'value' is not a member of
   * 'std::is_same<...>''.  re2c has one such site, and *one site is
   * what made it worth looking at rather than what made it worth
   * fixing*: every trait in this library is an ALIAS for a
   * `true_type'/`false_type', so the name was missing from exactly one
   * class and adding it here reaches all of them at once.
   *
   * The call operator stays.  It is what the library's own several
   * hundred internal uses are written in, and *a second convention
   * inside one library is worse than one deviation* -- so this adds
   * the standard's name beside the library's rather than replacing it.
   */
  static constexpr value_type value = t_value;
  /**
   * @brief Value getter.
   *
   * @return The current constant value.
   */
  constexpr value_type operator()() const noexcept;
  /**
   * @brief Conversion to the constant, as the standard requires.
   *
   * `if (is_same<A, B>{})' is as ordinary as `::value' and costs the
   * same one line.
   *
   * @return The current constant value.
   */
  constexpr operator value_type() const noexcept {
    return t_value;
  }
};

/**
 * @brief Out-of-class definition of the constant.
 *
 * Required before C++17 whenever the member is odr-used -- bound to a
 * reference, say -- and harmless after.  *Leaving it out gives a clean
 * compile and a link error*, which is the half of this change that a
 * syntax-only harness cannot see.
 *
 * @tparam t_type The type of value.
 * @tparam t_value The current constant value.
 */
template<class t_type, t_type t_value>
constexpr t_type integral_constant<t_type, t_value>::value;

/**
 * @brief Value getter.
 *
 * @tparam t_type The type of value.
 * @tparam t_value The current constant value.
 *
 * @return The current constant value.
 */
template<class t_type, t_type t_value>
constexpr auto integral_constant<t_type, t_value>::operator()() const noexcept -> value_type {
  return t_value;
}

/**
 * @brief The metaprogramming boolean constant value class.
 *
 * @tparam t_value The current constant value.
 */
template<bool t_value> using bool_constant = integral_constant<bool, t_value>;

/**
 * @brief The metaprogramming true boolean constant value class.
 *
 */
using true_type = bool_constant<true>;

/**
 * @brief The metaprogramming false boolean constant value class.
 *
 */
using false_type = bool_constant<false>;

} // namespace std

#endif // PSTL_INTEGRAL_CONSTANT_H
