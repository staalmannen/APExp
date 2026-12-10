// ***************************************************************************
// * APExp addition to the Paragon Portable STL.
// *
// * Project="APExp" File="sort.h"
// *
// * SPDX-License-Identifier: MIT
// ***************************************************************************
#ifndef PSTL_SORT_H
#define PSTL_SORT_H

// ---- WHY IT IS INTROSORT AND NOT QUICKSORT --------------------------
//
// `sort' is only 3 call sites in re2c, which makes it tempting to
// write the eight-line quicksort -- and that is the trade to refuse.
// The standard requires O(n log n) WORST CASE since C++11, and a plain
// quicksort is O(n^2) on an already-sorted range, which is exactly the
// shape a code generator feeds it (rule lists, tag lists, state lists,
// all built in order).  *A sort that is quadratic on sorted input is
// not slow on a pathological case; it is slow on the normal one.*
//
// So: introsort.  Median-of-three quicksort, insertion sort below a
// threshold, and a heapsort fallback once the recursion passes
// 2*floor(log2(n)) -- which is what bounds the worst case.
//
// The heap operations are INTERNAL.  `make_heap'/`sort_heap' are
// standard names and nothing in this tree asks for them; exporting a
// name because the implementation happens to have one is how a library
// grows an interface nobody chose.

#include "../metaprogramming/reference_modifications/remove_reference.h"
#include "../utility/general/move.h"
#include "../utility/general/swap.h"

namespace std {

namespace sort_helper {
  /**
   * @brief Ranges shorter than this are finished by insertion sort.
   *
   * The usual constant.  Insertion sort wins below it because it is
   * branch-light and in-cache, not because of the asymptotics.
   */
  enum { k_insertion_threshold = 16 };

  /**
   * @brief Default ordering, so the two public overloads share one
   * implementation rather than two copies of it.
   */
  class less final {
  public:
    /**
     * @brief Applies `<'.
     * @tparam t_type1 Left type.
     * @tparam t_type2 Right type.
     * @param lhv Left value.
     * @param rhv Right value.
     * @return true if lhv < rhv.
     */
    template<class t_type1, class t_type2> bool operator()(t_type1 const &lhv, t_type2 const &rhv) const {
      return lhv < rhv;
    }
  };

  /**
   * @brief Insertion sort of [first, last).
   * @tparam t_iterator Random access iterator type.
   * @tparam t_compare Comparator type.
   * @param first Beginning of the range.
   * @param last One past the end.
   * @param comp The comparator.
   */
  template<class t_iterator, class t_compare>
  void insertion_sort(t_iterator first, t_iterator last, t_compare comp) {
    if (first == last) {
      return;
    }
    for (t_iterator pos = first + 1; pos != last; static_cast<void>(++pos)) {
      // ***NOT `typename t_iterator::value_type'.***  That spelling
      // works for a class iterator and not for a POINTER, and a
      // pointer is the commonest random-access iterator there is --
      // `std::sort(v, v + n)' on an array.  The first draft had it,
      // and `cxx-pair-test' section 8 found it on the first run:
      // `'int*' is not a class, struct, or union type'.
      typename ::std::remove_reference<decltype(*pos)>::type val = ::std::move(*pos);
      t_iterator                                             hol = pos;
      while ((hol != first) && comp(val, *(hol - 1))) {
        *hol = ::std::move(*(hol - 1));
        --hol;
      }
      *hol = ::std::move(val);
    }
  }

  /**
   * @brief Sifts the element at `start' down a heap of `count'
   * elements rooted at `first'.
   * @tparam t_iterator Random access iterator type.
   * @tparam t_diff Difference type.
   * @tparam t_compare Comparator type.
   * @param first Root of the heap.
   * @param start Index of the element to sift.
   * @param count Number of elements in the heap.
   * @param comp The comparator.
   */
  template<class t_iterator, class t_diff, class t_compare>
  void sift_down(t_iterator first, t_diff start, t_diff count, t_compare comp) {
    t_diff root = start;
    while (((2 * root) + 1) < count) {
      t_diff child = (2 * root) + 1;
      if (((child + 1) < count) && comp(*(first + child), *(first + child + 1))) {
        ++child;
      }
      if (!comp(*(first + root), *(first + child))) {
        return;
      }
      ::std::swap(*(first + root), *(first + child));
      root = child;
    }
  }

  /**
   * @brief Heapsort of [first, last): the worst-case guarantee.
   * @tparam t_iterator Random access iterator type.
   * @tparam t_compare Comparator type.
   * @param first Beginning of the range.
   * @param last One past the end.
   * @param comp The comparator.
   */
  template<class t_iterator, class t_compare> void heap_sort(t_iterator first, t_iterator last, t_compare comp) {
    auto count = last - first;
    if (count < 2) {
      return;
    }
    for (auto start = (count - 2) / 2; start >= 0; static_cast<void>(--start)) {
      sift_down(first, start, count, comp);
      if (0 == start) {
        break;
      }
    }
    for (auto end = count - 1; end > 0; static_cast<void>(--end)) {
      ::std::swap(*first, *(first + end));
      sift_down(first, static_cast<decltype(end)>(0), end, comp);
    }
  }

  /**
   * @brief Orders the three named elements, so the median ends at `b'.
   *
   * It orders all three rather than only moving the median, because
   * the partition below uses the two outer ones as SENTINELS: with
   * `*a <= *b <= *c' and the pivot value taken from `*b', both scans
   * are guaranteed to stop inside the range and neither needs a bounds
   * test in its inner loop.
   *
   * @tparam t_iterator Random access iterator type.
   * @tparam t_compare Comparator type.
   * @param iter_a First element.
   * @param iter_b Middle element (receives the median).
   * @param iter_c Last element.
   * @param comp The comparator.
   */
  template<class t_iterator, class t_compare>
  void sort_three(t_iterator iter_a, t_iterator iter_b, t_iterator iter_c, t_compare comp) {
    if (comp(*iter_b, *iter_a)) {
      ::std::swap(*iter_a, *iter_b);
    }
    if (comp(*iter_c, *iter_b)) {
      ::std::swap(*iter_b, *iter_c);
      if (comp(*iter_b, *iter_a)) {
        ::std::swap(*iter_a, *iter_b);
      }
    }
  }

  /**
   * @brief Introsort of [first, last).
   * @tparam t_iterator Random access iterator type.
   * @tparam t_compare Comparator type.
   * @param first Beginning of the range.
   * @param last One past the end.
   * @param depth Remaining quicksort recursion budget.
   * @param comp The comparator.
   */
  template<class t_iterator, class t_compare>
  void intro_sort(t_iterator first, t_iterator last, int depth, t_compare comp) {
    while ((last - first) > static_cast<decltype(last - first)>(k_insertion_threshold)) {
      if (depth <= 0) {
        heap_sort(first, last, comp);
        return;
      }
      --depth;
      // ***HOARE'S ORIGINAL PARTITION, AND THE FIRST DRAFT WAS NOT.***
      // That one kept the pivot at `*first' and guarded both inner
      // scans with `lhv < rhv', which stops the second scan early and
      // leaves elements above the pivot below the split point:
      // `cxx-pair-test' sections 8a, 8b, 8c and 8e failed and 8d, 8f,
      // 8g and 8h passed -- *the all-equal, two-element, one-element
      // and string cases are exactly the ones a broken partition gets
      // right*, which is why the test has eight and not three.
      //
      // Hoare's form also splits an ALL-EQUAL range down the middle,
      // where the pivot-at-the-end forms walk one element at a time
      // and are quadratic on it.  Both pointers move on an equal
      // element, which is the whole trick.
      t_iterator mid = first + ((last - first) / 2);
      sort_three(first, mid, last - 1, comp);
      typename ::std::remove_reference<decltype(*mid)>::type pivot = *mid;
      t_iterator                                             lhv   = first;
      t_iterator                                             rhv   = last - 1;
      for (;;) {
        // No bounds test: `sort_three' left *first <= pivot <= *(last-1),
        // so the pivot's own position stops each scan.
        while (comp(*lhv, pivot)) {
          ++lhv;
        }
        while (comp(pivot, *rhv)) {
          --rhv;
        }
        if (lhv >= rhv) {
          break;
        }
        ::std::swap(*lhv, *rhv);
        ++lhv;
        --rhv;
      }
      // [first, rhv + 1) <= pivot <= [rhv + 1, last).
      // Recur into the SMALLER half and loop on the larger, so the
      // stack depth is O(log n) whatever the partition does.
      if ((rhv + 1 - first) < (last - (rhv + 1))) {
        intro_sort(first, rhv + 1, depth, comp);
        first = rhv + 1;
      } else {
        intro_sort(rhv + 1, last, depth, comp);
        last = rhv + 1;
      }
    }
    insertion_sort(first, last, comp);
  }

  /**
   * @brief 2*floor(log2(n)), the recursion budget.
   * @tparam t_diff Difference type.
   * @param count Number of elements.
   * @return The budget.
   */
  template<class t_diff> int depth_limit(t_diff count) {
    int lg = 0;
    while (count > 1) {
      count >>= 1;
      ++lg;
    }
    return 2 * lg;
  }
} // namespace sort_helper

/**
 * @brief Sorts [first, last) with a comparator.
 * @tparam t_iterator Random access iterator type.
 * @tparam t_compare Comparator type.
 * @param first Beginning of the range.
 * @param last One past the end.
 * @param comp The comparator.
 */
template<class t_iterator, class t_compare> inline static void sort(t_iterator first, t_iterator last, t_compare comp) {
  if ((last - first) < 2) {
    return;
  }
  sort_helper::intro_sort(first, last, sort_helper::depth_limit(last - first), comp);
}

/**
 * @brief Sorts [first, last) with `<'.
 * @tparam t_iterator Random access iterator type.
 * @param first Beginning of the range.
 * @param last One past the end.
 */
template<class t_iterator> inline static void sort(t_iterator first, t_iterator last) {
  ::std::sort(first, last, sort_helper::less{});
}

} // namespace std

#endif // PSTL_SORT_H
