// ***************************************************************************
// * APExp addition to the Paragon Portable STL.
// *
// * Project="APExp" File="pair.h"
// *
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_PAIR_H
#define PSTL_PAIR_H

// ---- WHY THIS EXISTS -------------------------------------------------
//
// ***THERE WAS NO `std::pair' ANYWHERE IN THIS LIBRARY***, measured:
// portable_stl uses `tuple<A, B>' for every two-element value, and
// `map::value_type' was `tuple<key_type const, mapped_type>'.  That is
// a legitimate choice inside a library that only has to satisfy
// itself, and it is not one a PROGRAM can meet: `it->second' on a map
// iterator is the most ordinary line anyone writes, and `tuple' has no
// `second'.
//
// `cxxapp-host.sh re2c' answered **11 of 67 objects, 145 uses of
// `std::pair', 34 uses of `.first'/`.second' on a `tuple'** -- one
// gap, counted rather than guessed, and the dominant one by an order
// of magnitude.  *The other four names it reported (`for_each',
// `fill', `sort', `make_pair') are ordinary additions; this one is a
// type the containers' own interfaces are written in.*
//
// ---- WHAT MAKES IT A DROP-IN RATHER THAN A SECOND TYPE ---------------
//
// The containers reach into their value_type through `get<0>' and
// `get<1>' -- **45 sites inside `tree.h', `map.h', `set.h' and
// `value_type_impl.h' alone** -- so a `pair' that only had `first' and
// `second' would require every one of those to change, and would be
// the second convention inside one library that this tree's own notes
// say is worse than one deviation.  So `pair' is tuple-like: it
// specialises `tuple_size' and `tuple_element' and overloads `get<N>',
// and the containers' existing code goes on working untouched.
//
// ---- AND IT CANNOT FAIL, WHICH IS WHY IT HAS PLAIN CONSTRUCTORS ------
//
// This library returns `expected' from anything that allocates.  A
// `pair' allocates nothing -- it is two members by value -- so its
// constructors are ordinary and there is no `make_pair' factory in the
// `expected' sense.  `make_pair' here is the standard's function, a
// deduction helper, and not this library's `make_*' convention.
// *Reading the convention off `vector::push_back' and applying it to a
// type that cannot fail would have produced an `expected<pair>' that
// no caller could use in a `map'.*

#include "../../memory/addressof.h"
#include "../../metaprogramming/other_transformations/decay.h"
#include "../../metaprogramming/reference_modifications/remove_reference.h"
#include "../general/forward.h"
#include "../general/move.h"
#include "../../metaprogramming/integer_sequence/make_index_sequence.h"
#include "../general/swap.h"
#include "../piecewise_construct.h"
#include "../tuple/tuple.h"
#include "../tuple/tuple_element.h"
#include "../tuple/tuple_get.h"
#include "../tuple/tuple_size.h"
#include "fwd_decl_pair.h"

namespace std {

/**
 * @brief Two heterogeneous values, with the standard's names for them.
 *
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 */
template<class t_type1, class t_type2> class pair final {
public:
  /**
   * @brief Type of the first member.
   */
  using first_type  = t_type1;
  /**
   * @brief Type of the second member.
   */
  using second_type = t_type2;

  /**
   * @brief The first member.
   */
  t_type1 first;
  /**
   * @brief The second member.
   */
  t_type2 second;

  /**
   * @brief Value-initialises both members.
   *
   * *Value-initialisation and not default-initialisation*: the
   * standard requires `pair<int, int>()' to be `{0, 0}', and this
   * tree already has `initzero-test' for the same rule one layer down
   * in the compiler, after a compound literal that failed to zero
   * what its list omitted crashed muon.
   */
  constexpr pair() : first(), second() {
  }

  /**
   * @brief Copies both members.
   * @param value1 Value for the first member.
   * @param value2 Value for the second member.
   */
  constexpr pair(t_type1 const &value1, t_type2 const &value2) : first(value1), second(value2) {
  }

  /**
   * @brief Constructs from anything the members convert from.
   * @tparam t_other1 Type of the first argument.
   * @tparam t_other2 Type of the second argument.
   * @param value1 Value for the first member.
   * @param value2 Value for the second member.
   */
  template<class t_other1, class t_other2>
  constexpr pair(t_other1 &&value1, t_other2 &&value2)
      : first(::std::forward<t_other1>(value1)), second(::std::forward<t_other2>(value2)) {
  }

  /**
   * @brief Converting copy.
   * @tparam t_other1 First member type of the source.
   * @tparam t_other2 Second member type of the source.
   * @param other Source pair.
   */
  template<class t_other1, class t_other2>
  constexpr pair(pair<t_other1, t_other2> const &other) : first(other.first), second(other.second) {
  }

  /**
   * @brief Converting move.
   * @tparam t_other1 First member type of the source.
   * @tparam t_other2 Second member type of the source.
   * @param other Source pair.
   */
  template<class t_other1, class t_other2>
  constexpr pair(pair<t_other1, t_other2> &&other)
      : first(::std::move(other.first)), second(::std::move(other.second)) {
  }

  /**
   * @brief Constructs each member in place from its own tuple of
   * arguments.
   *
   * ***NOT OPTIONAL, AND IT WAS LEFT OUT OF THE FIRST DRAFT.***
   * `map::try_emplace' and `map::emplace' build their value_type as
   *
   *     pair(piecewise_construct, forward_as_tuple(key), tuple<>())
   *
   * so a `pair' without this constructor compiles everywhere except
   * inside the one container the type was added for -- and the
   * diagnostic arrives in `memory/construct_at.h', four headers away
   * from anything that mentions `pair'.  *Caught because the existing
   * `cxx-library-test.cpp' was re-run against the change rather than
   * only the new case*, which is this tree's own rule about asking
   * what a green run would have printed.
   *
   * @tparam t_args1 Argument types for the first member.
   * @tparam t_args2 Argument types for the second member.
   * @param args1 Arguments for the first member.
   * @param args2 Arguments for the second member.
   */
  template<class... t_args1, class... t_args2>
  pair(::std::piecewise_construct_t, ::std::tuple<t_args1...> args1, ::std::tuple<t_args2...> args2)
      : pair(args1,
             args2,
             ::std::make_index_sequence<sizeof...(t_args1)>{},
             ::std::make_index_sequence<sizeof...(t_args2)>{}) {
  }

  pair(pair const &)     = default;
  pair(pair &&)          = default;
  ~pair()                = default;

  /**
   * @brief Copy assignment.
   * @param other Source pair.
   * @return This pair.
   */
  pair &operator=(pair const &other) {
    first  = other.first;
    second = other.second;
    return *this;
  }

  /**
   * @brief Move assignment.
   * @param other Source pair.
   * @return This pair.
   */
  pair &operator=(pair &&other) {
    first  = ::std::move(other.first);
    second = ::std::move(other.second);
    return *this;
  }

  /**
   * @brief Converting assignment.
   * @tparam t_other1 First member type of the source.
   * @tparam t_other2 Second member type of the source.
   * @param other Source pair.
   * @return This pair.
   */
  template<class t_other1, class t_other2> pair &operator=(pair<t_other1, t_other2> const &other) {
    first  = other.first;
    second = other.second;
    return *this;
  }

  /**
   * @brief Exchanges the members of two pairs.
   * @param other The other pair.
   */
  void swap(pair &other) {
    ::std::swap(first, other.first);
    ::std::swap(second, other.second);
  }

private:
  /**
   * @brief Unpacks the two argument tuples into the two members.
   * @tparam t_args1 Argument types for the first member.
   * @tparam t_args2 Argument types for the second member.
   * @tparam t_idx1 Indices into the first tuple.
   * @tparam t_idx2 Indices into the second tuple.
   * @param args1 Arguments for the first member.
   * @param args2 Arguments for the second member.
   */
  template<class... t_args1, class... t_args2, ::std::size_t... t_idx1, ::std::size_t... t_idx2>
  pair(::std::tuple<t_args1...> &args1,
       ::std::tuple<t_args2...> &args2,
       ::std::index_sequence<t_idx1...>,
       ::std::index_sequence<t_idx2...>)
      : first(::std::forward<t_args1>(::std::get<t_idx1>(args1))...)
      , second(::std::forward<t_args2>(::std::get<t_idx2>(args2))...) {
  }
};

/**
 * @brief Makes a pair, deducing the member types.
 *
 * `decay' and not the argument type: this is the standard's rule, and
 * it is what makes `make_pair("a", 1)' a `pair<char const *, int>'
 * rather than a pair of references to a temporary and an array.
 *
 * @tparam t_type1 Deduced type of the first argument.
 * @tparam t_type2 Deduced type of the second argument.
 * @param value1 Value for the first member.
 * @param value2 Value for the second member.
 * @return The pair.
 */
template<class t_type1, class t_type2>
constexpr pair<typename ::std::decay<t_type1>::type, typename ::std::decay<t_type2>::type> make_pair(
  t_type1 &&value1, t_type2 &&value2) {
  return pair<typename ::std::decay<t_type1>::type, typename ::std::decay<t_type2>::type>(
    ::std::forward<t_type1>(value1), ::std::forward<t_type2>(value2));
}

/**
 * @brief Exchanges the members of two pairs.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 */
template<class t_type1, class t_type2> void swap(pair<t_type1, t_type2> &lhv, pair<t_type1, t_type2> &rhv) {
  lhv.swap(rhv);
}

/**
 * @brief Equality: both members equal.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if both members compare equal.
 */
template<class t_type1, class t_type2>
constexpr bool operator==(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return (lhv.first == rhv.first) && (lhv.second == rhv.second);
}

/**
 * @brief Inequality.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if the pairs differ.
 */
template<class t_type1, class t_type2>
constexpr bool operator!=(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return !(lhv == rhv);
}

/**
 * @brief Lexicographic less-than: `first' decides unless it is equal.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if lhv sorts before rhv.
 */
template<class t_type1, class t_type2>
constexpr bool operator<(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return (lhv.first < rhv.first) || (!(rhv.first < lhv.first) && (lhv.second < rhv.second));
}

/**
 * @brief Greater-than.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if rhv sorts before lhv.
 */
template<class t_type1, class t_type2>
constexpr bool operator>(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return rhv < lhv;
}

/**
 * @brief Less-or-equal.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if lhv does not sort after rhv.
 */
template<class t_type1, class t_type2>
constexpr bool operator<=(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return !(rhv < lhv);
}

/**
 * @brief Greater-or-equal.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param lhv Left pair.
 * @param rhv Right pair.
 * @return true if lhv does not sort before rhv.
 */
template<class t_type1, class t_type2>
constexpr bool operator>=(pair<t_type1, t_type2> const &lhv, pair<t_type1, t_type2> const &rhv) {
  return !(lhv < rhv);
}

// ---- tuple-like access ------------------------------------------------
//
// The containers index their value_type with `get<0>'/`get<1>' in 45
// places.  Without these a `pair'-typed value_type would have made
// every one of them a compile error, and the change would have stopped
// being "give the standard type its standard name" and started being a
// rewrite of the associative containers.

namespace pair_helper {
  /**
   * @brief Member selection by index, since a function template cannot
   * be partially specialised.
   * @tparam t_idx Index of the member.
   */
  template<::std::size_t t_idx> class pair_get;

  /**
   * @brief Selects the first member.
   */
  template<> class pair_get<0U> final {
  public:
    /**
     * @brief Selects from an lvalue.
     * @tparam t_type1 Type of the first member.
     * @tparam t_type2 Type of the second member.
     * @param value The pair.
     * @return Reference to the first member.
     */
    template<class t_type1, class t_type2> constexpr static t_type1 &get(pair<t_type1, t_type2> &value) {
      return value.first;
    }

    /**
     * @brief Selects from a const lvalue.
     * @tparam t_type1 Type of the first member.
     * @tparam t_type2 Type of the second member.
     * @param value The pair.
     * @return Reference to the first member.
     */
    template<class t_type1, class t_type2>
    constexpr static t_type1 const &get(pair<t_type1, t_type2> const &value) {
      return value.first;
    }
  };

  /**
   * @brief Selects the second member.
   */
  template<> class pair_get<1U> final {
  public:
    /**
     * @brief Selects from an lvalue.
     * @tparam t_type1 Type of the first member.
     * @tparam t_type2 Type of the second member.
     * @param value The pair.
     * @return Reference to the second member.
     */
    template<class t_type1, class t_type2> constexpr static t_type2 &get(pair<t_type1, t_type2> &value) {
      return value.second;
    }

    /**
     * @brief Selects from a const lvalue.
     * @tparam t_type1 Type of the first member.
     * @tparam t_type2 Type of the second member.
     * @param value The pair.
     * @return Reference to the second member.
     */
    template<class t_type1, class t_type2>
    constexpr static t_type2 const &get(pair<t_type1, t_type2> const &value) {
      return value.second;
    }
  };
} // namespace pair_helper

/**
 * @brief The t_idx'th member of a pair.
 * @tparam t_idx Index of the member.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param value The pair.
 * @return Reference to the member.
 */
template<::std::size_t t_idx, class t_type1, class t_type2>
constexpr auto get(pair<t_type1, t_type2> &value) -> decltype(pair_helper::pair_get<t_idx>::get(value)) {
  return pair_helper::pair_get<t_idx>::get(value);
}

/**
 * @brief The t_idx'th member of a const pair.
 * @tparam t_idx Index of the member.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param value The pair.
 * @return Reference to the member.
 */
template<::std::size_t t_idx, class t_type1, class t_type2>
constexpr auto get(pair<t_type1, t_type2> const &value) -> decltype(pair_helper::pair_get<t_idx>::get(value)) {
  return pair_helper::pair_get<t_idx>::get(value);
}

/**
 * @brief The t_idx'th member of an rvalue pair.
 * @tparam t_idx Index of the member.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 * @param value The pair.
 * @return Rvalue reference to the member.
 */
template<::std::size_t t_idx, class t_type1, class t_type2>
constexpr auto get(pair<t_type1, t_type2> &&value)
  -> typename ::std::remove_reference<decltype(pair_helper::pair_get<t_idx>::get(value))>::type && {
  return ::std::move(pair_helper::pair_get<t_idx>::get(value));
}

namespace tuple_helper {
  /**
   * @brief A pair has two elements.
   * @tparam t_type1 Type of the first member.
   * @tparam t_type2 Type of the second member.
   */
  template<class t_type1, class t_type2> class tuple_size_wrapper<pair<t_type1, t_type2>> final {
  public:
    /**
     * @brief Result type-value.
     */
    using value = ::std::integral_constant<::std::size_t, 2U>;
  };
} // namespace tuple_helper

/**
 * @brief Type of a pair's first member.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 */
template<class t_type1, class t_type2> class tuple_element<0U, pair<t_type1, t_type2>> {
public:
  /**
   * @brief Result type.
   */
  using type = t_type1;
};

/**
 * @brief Type of a pair's second member.
 * @tparam t_type1 Type of the first member.
 * @tparam t_type2 Type of the second member.
 */
template<class t_type1, class t_type2> class tuple_element<1U, pair<t_type1, t_type2>> {
public:
  /**
   * @brief Result type.
   */
  using type = t_type2;
};

} // namespace std

#endif // PSTL_PAIR_H
