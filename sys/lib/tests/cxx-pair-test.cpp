/*
 * cxx-pair-test.cpp -- std::pair, and the three algorithms beside it.
 *
 * FROM: re2c.  `cxxapp-host.sh re2c' answered **11 of 67 objects**, and
 * the list it printed was one gap and four small ones:
 *
 *      145  std::pair          34 of them `.first'/`.second' on a map's
 *                              value_type, which was `tuple<K const, V>'
 *       55  std::for_each
 *       11  std::fill
 *        3  std::sort
 *        3  std::make_pair
 *
 * ***THERE WAS NO `std::pair' ANYWHERE IN THE LIBRARY***, measured.
 * portable_stl uses `tuple<A, B>' for every two-element value, which is
 * a coherent choice inside a library that only has to satisfy itself
 * and is not one a PROGRAM can meet: `it->second' on a map iterator is
 * the most ordinary line anyone writes.
 *
 * ---- WHAT THIS ASSERTS, AND WHY EACH SECTION EXISTS -----------------
 *
 * 1  pair itself: value-initialisation, the converting constructors,
 *    assignment, swap, and the six comparisons.
 * 2  make_pair's DECAY.  `make_pair("a", 1)' must be
 *    `pair<char const *, int>' and not a pair of a reference to a
 *    temporary and an array -- the one place the standard's rule is
 *    not what a naive forwarding implementation gives.
 * 3  tuple-like access: `get<0>', `tuple_size', `tuple_element'.  The
 *    containers reach into their value_type through `get<N>' in 45
 *    places, so a `pair' without these would have required rewriting
 *    the associative containers instead of naming a type.
 * 4  the piecewise_construct constructor.  *Left out of the first
 *    draft*, and the diagnostic landed in `memory/construct_at.h',
 *    four headers from anything that says `pair' -- `map::try_emplace'
 *    builds its value_type that way.
 * 5  map and set through a pair-typed value_type: `it->first',
 *    `it->second', and `insert' read as a pair.
 * 6  for_each RETURNS THE FUNCTION.  A stateful functor is most of
 *    what for_each is for, and a `void' return compiles every call
 *    site and silently loses the result at the ones that read it.
 * 7  fill over a range.
 * 8  sort: a comparator, an ALREADY-SORTED input, a reverse-sorted
 *    one, and one with many equal keys.  *The sorted case is the
 *    point*: a plain quicksort is O(n^2) on it, and sorted input is
 *    exactly what a code generator produces.  This asserts the ORDER
 *    rather than the time, so it cannot catch a slow sort -- what it
 *    catches is the median-of-three and the partition being wrong on
 *    the inputs where a naive pivot breaks.
 * 9  `integral_constant::value'.  The library spells the constant
 *    `integral_constant<...>{}()' and programs spell it `::value';
 *    only the call form existed, so `std::is_same<A, B>::value'
 *    answered `'value' is not a member'.  Every trait here is an
 *    ALIAS for a true_type/false_type, so one class was missing the
 *    name and all of them get it back.
 *
 * ---- TWO ARMS ------------------------------------------------------
 *
 * `-DREFERENCE' builds the identical file against libstdc++, which
 * answers the same questions for one flag.  ***THAT ARM HAS PAID FOR
 * ITSELF TWICE IN THIS LIBRARY ALREADY***: it found an iostream test
 * that asserted the C++98 extraction rule where C++11 zeroes the
 * value, and a deque control that could not fire.
 *
 * The APExp-only sections are the ones where this library's
 * exception-free convention shows: `insert' returns
 * `expected<pair<iterator, bool>>' rather than a pair.  They are
 * `#ifndef REFERENCE', and the body text is otherwise identical in
 * both arms so that a difference is a RESULT and not a transcription.
 *
 * Build:
 *   subject:    sh hostkencc/cxxlib-host.sh --pair
 *   on the VM:  eccp -o cxx-pair-test cxx-pair-test.cpp && ./cxx-pair-test
 *
 * Print PASS/FAIL per case; exit with the number of failures.
 */

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <stdio.h>

static int failures = 0;

static void check(bool ok, char const *what) {
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) {
        ++failures;
    }
}

/*
 * The one arm difference, kept to a single helper so that every
 * assertion below reads the same in both builds.  libstdc++'s
 * `insert' answers a pair; this library's answers
 * `expected<pair, std_error>' and the pair is behind `.value()'.
 */
#ifdef REFERENCE
template<class t_result> static t_result ap(t_result r) {
    return r;
}
#else
template<class t_result> static auto ap(t_result r) -> decltype(r.value()) {
    return r.value();
}
#endif

struct Counter {
    int n;
    Counter() : n(0) {
    }
    void operator()(int) {
        ++n;
    }
};

int main() {
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("cxx-pair-test: starting\n");

    /* ---- 1. pair itself ------------------------------------------ */
    {
        std::pair<int, int> z;
        check(z.first == 0 && z.second == 0, "1a a default-constructed pair VALUE-initialises both members");

        std::pair<int, char const *> p(7, "seven");
        check(p.first == 7 && p.second[0] == 's', "1b the two-argument constructor");

        std::pair<long, std::string> q(p.first, std::string("seven"));
        check(q.first == 7L, "1c construction from convertible arguments");

        std::pair<long, long> a(1, 2);
        std::pair<int, int>   b(1, 2);
        std::pair<long, long> c(b);
        check(c.first == 1L && c.second == 2L, "1d the converting copy constructor");

        std::pair<int, int> d(9, 9);
        d = b;
        check(d.first == 1 && d.second == 2, "1e assignment");

        std::pair<int, int> e(3, 4);
        std::pair<int, int> f(5, 6);
        e.swap(f);
        check(e.first == 5 && f.first == 3, "1f member swap");
        std::swap(e, f);
        check(e.first == 3 && f.first == 5, "1g free swap");

        std::pair<int, int> g(1, 2);
        std::pair<int, int> h(1, 3);
        std::pair<int, int> i(2, 0);
        check(g == g && g != h, "1h equality compares BOTH members");
        check(g < h, "1i less-than falls through to the second member when the first ties");
        check(g < i && !(i < g), "1j less-than is decided by the first member when it differs");
        check(h > g && g <= g && g >= g, "1k the other three comparisons");
    }

    /* ---- 2. make_pair decays ------------------------------------- */
    {
        int        n = 5;
        auto       m = std::make_pair("abc", n);
        /*
         * If `make_pair' forwarded without decaying, `first' would be
         * `char const (&)[4]' and this assignment would not compile.
         */
        m.first      = "de";
        check(m.second == 5 && m.first[0] == 'd', "2a make_pair DECAYS its arguments");
        check(std::is_same<decltype(m.first), char const *>::value, "2b and the decayed type is the pointer");
    }

    /* ---- 3. tuple-like access ------------------------------------ */
    {
        std::pair<int, char> p(4, 'x');
        check(std::get<0>(p) == 4 && std::get<1>(p) == 'x', "3a get<N> on a pair");
        std::get<0>(p) = 9;
        check(p.first == 9, "3b get<N> yields a reference");
        std::pair<int, char> const cp(1, 'y');
        check(std::get<1>(cp) == 'y', "3c get<N> on a const pair");
        check(std::tuple_size<std::pair<int, char>>::value == 2U, "3d tuple_size of a pair is 2");
        check(std::is_same<std::tuple_element<1, std::pair<int, char>>::type, char>::value,
              "3e tuple_element names the member type");
    }

    /* ---- 4. piecewise_construct ---------------------------------- */
    {
        std::pair<std::string, int> p(
            std::piecewise_construct, std::forward_as_tuple(3U, 'z'), std::forward_as_tuple(11));
        check(p.first == std::string("zzz") && p.second == 11, "4a the piecewise_construct constructor");
    }

    /* ---- 5. map and set through a pair value_type ---------------- */
    {
        std::map<int, int> m;
        auto               r = ap(m.insert(std::pair<int const, int>(1, 100)));
        check(r.second, "5a map::insert reports that a new key was inserted");
        check(r.first->first == 1 && r.first->second == 100, "5b and the iterator is a pair with first/second");

        auto r2 = ap(m.insert(std::pair<int const, int>(1, 200)));
        check(!r2.second && r2.first->second == 100, "5c inserting a duplicate key reports false and keeps the value");

        int sum = 0;
        for (std::map<int, int>::iterator it = m.begin(); it != m.end(); ++it) {
            sum += it->second;
        }
        check(sum == 100, "5d iterating a map reads ->second");

        std::set<int> s;
        check(ap(s.insert(5)).second && !ap(s.insert(5)).second, "5e set::insert reports first-time insertion");

        std::map<int, std::string> tm;
        tm[3] = "three";
        check(tm[3] == std::string("three"), "5f operator[] on a map");
    }

    /* ---- 6. for_each returns the function ------------------------ */
    {
        int             v[] = {1, 2, 3, 4};
        Counter         c   = std::for_each(v, v + 4, Counter());
        check(c.n == 4, "6a for_each RETURNS the function object, with its state");

        int total = 0;
        std::for_each(v, v + 4, [&total](int x) { total += x; });
        check(total == 10, "6b and it visits every element exactly once");

        std::for_each(v, v, [&total](int) { total = -1; });
        check(total == 10, "6c an empty range calls nothing");
    }

    /* ---- 7. fill ------------------------------------------------- */
    {
        int v[5] = {1, 2, 3, 4, 5};
        std::fill(v + 1, v + 4, 7);
        check(v[0] == 1 && v[1] == 7 && v[3] == 7 && v[4] == 5, "7a fill writes exactly the half-open range");

        std::vector<int> w;
        for (int i = 0; i < 6; ++i) {
            w.push_back(i);
        }
        std::fill(w.begin(), w.end(), 0);
        bool allz = true;
        for (size_t i = 0; i < w.size(); ++i) {
            allz = allz && (w[i] == 0);
        }
        check(allz, "7b fill over a container's iterators");
    }

    /* ---- 8. sort ------------------------------------------------- */
    {
        /*
         * 40 elements is past the insertion-sort threshold (16), so
         * these reach the quicksort and, for the first two, the
         * partition shape a naive pivot is quadratic on.
         */
        int const  k = 40;
        int        v[k];
        bool       ok;
        size_t     i;

        for (i = 0; i < (size_t)k; ++i) {
            v[i] = (int)i; /* ALREADY SORTED */
        }
        std::sort(v, v + k);
        ok = true;
        for (i = 1; i < (size_t)k; ++i) {
            ok = ok && (v[i - 1] <= v[i]);
        }
        check(ok && v[0] == 0 && v[k - 1] == k - 1, "8a sorting an already-sorted range keeps it sorted");

        for (i = 0; i < (size_t)k; ++i) {
            v[i] = k - (int)i; /* REVERSE SORTED */
        }
        std::sort(v, v + k);
        ok = true;
        for (i = 1; i < (size_t)k; ++i) {
            ok = ok && (v[i - 1] <= v[i]);
        }
        check(ok && v[0] == 1 && v[k - 1] == k, "8b sorting a reverse-sorted range");

        for (i = 0; i < (size_t)k; ++i) {
            v[i] = (int)(i * 7919U % 101U); /* scattered, with repeats */
        }
        std::sort(v, v + k);
        ok = true;
        for (i = 1; i < (size_t)k; ++i) {
            ok = ok && (v[i - 1] <= v[i]);
        }
        check(ok, "8c sorting a scattered range with repeats");

        for (i = 0; i < (size_t)k; ++i) {
            v[i] = 3; /* ALL EQUAL -- the partition's degenerate case */
        }
        std::sort(v, v + k);
        ok = true;
        for (i = 0; i < (size_t)k; ++i) {
            ok = ok && (v[i] == 3);
        }
        check(ok, "8d sorting a range whose elements are all equal");

        for (i = 0; i < (size_t)k; ++i) {
            v[i] = (int)i;
        }
        std::sort(v, v + k, [](int a, int b) { return a > b; });
        ok = true;
        for (i = 1; i < (size_t)k; ++i) {
            ok = ok && (v[i - 1] >= v[i]);
        }
        check(ok && v[0] == k - 1, "8e sort with a comparator");

        int two[2] = {2, 1};
        std::sort(two, two + 2);
        check(two[0] == 1 && two[1] == 2, "8f a two-element range");

        int one[1] = {1};
        std::sort(one, one + 1);
        check(one[0] == 1, "8g a one-element range is left alone");

        /*
         * The sort must be correct for a type whose comparison is not
         * the default one -- strings exercise the move-assignment the
         * insertion sort does, which an int cannot distinguish from a
         * copy.
         */
        std::vector<std::string> sv;
        sv.push_back("pear");
        sv.push_back("apple");
        sv.push_back("fig");
        std::sort(sv.begin(), sv.end());
        check(sv[0] == std::string("apple") && sv[2] == std::string("pear"), "8h sorting strings");
    }

    /* ---- 9. integral_constant::value ----------------------------- */
    {
        check(std::is_same<int, int>::value, "9a is_same<T, T>::value is true");
        check(!std::is_same<int, long>::value, "9b is_same<T, U>::value is false");
        check(std::true_type::value && !std::false_type::value, "9c true_type and false_type carry ::value");
        check(std::integral_constant<int, 7>::value == 7, "9d integral_constant<int, 7>::value is 7");
        check(std::is_same<int, int>{}, "9e and it still converts to its value");
    }

    printf("cxx-pair-test: %d failures\n", failures);
    return failures;
}
