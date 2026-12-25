// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Pair_Product_Order.cpp"
#define SIRKIT_TEST_EMBEDDED_MATRIX
#include "sorted_matrix_selection_reference_test.cpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
void check(const sirkit::PairProductOrder &actual, std::vector<std::int64_t> expected)
{
    std::sort(expected.begin(), expected.end());
    assert(actual.size() == expected.size());
    assert(actual.empty() == expected.empty());
    for (const auto rank : {std::uint64_t{0}, actual.size() + 1, std::uint64_t{UINT64_MAX}})
    {
        assert(!actual.kth_largest(rank));
        assert(!actual.kth_smallest_fast(rank));
        assert(!actual.kth_largest_fast(rank));
    }
    assert(!actual.kth_smallest(0));
    assert(!actual.kth_smallest(actual.size() + 1));
    for (std::size_t rank = 0; rank < expected.size(); ++rank)
    {
        const auto reverse = actual.size() - rank;
        assert(actual.kth_smallest(rank + 1) == expected[rank]);
        assert(actual.kth_largest(reverse) == expected[rank]);
        assert(actual.kth_smallest_fast(rank + 1) == expected[rank]);
        assert(actual.kth_largest_fast(reverse) == expected[rank]);
    }
    for (std::int64_t bound = -100; bound <= 100; bound += 3)
    {
        const auto it = std::upper_bound(expected.begin(), expected.end(), bound);
        const auto lo = std::lower_bound(expected.begin(), expected.end(), bound);
        assert(actual.count_below(bound) == static_cast<std::uint64_t>(lo - expected.begin()));
        assert(actual.count_equal(bound) == static_cast<std::uint64_t>(it - lo));
        assert(actual.count_at_most(bound) == static_cast<std::uint64_t>(it - expected.begin()));
    }
}

bool rank_overflows(std::int64_t first, std::int64_t second)
{
    try
    {
        const sirkit::PairProductOrder pair(std::array{first, second});
        static_cast<void>(pair.kth_smallest(1));
    }
    catch (const std::overflow_error &)
    {
        return true;
    }
    return false;
}
} // namespace

int main()
{
    test_sorted_matrix_selection();
    // Full words, a constant middle byte, low cardinality and colliding table slots.
    {
        std::mt19937_64 gen(20261221);
        std::vector<std::int64_t> collisions;
        for (std::uint64_t x = 1; collisions.size() < 12; ++x)
            if ((x * 0x9e3779b97f4a7c15ULL >> 54) == 0) collisions.push_back(x);
        for (int mode = 0; mode < 5; ++mode)
        {
            std::vector<std::int64_t> a(4097);
            for (auto &x : a)
            {
                x = static_cast<std::int64_t>(gen() >> 1);
                if (mode == 1) x = 1 + x % 100000;
                if (mode == 2) x = 1 + x % 11;
                if (mode == 3) x = collisions[gen() % collisions.size()];
                if (mode == 4) x = (x % 512) * 65536 + 1;
            }
            const std::array<std::int64_t, 1> b{1};
            const sirkit::PairProductOrder order(a, b);
            std::sort(a.begin(), a.end());
            for (auto rank : {1, 2, 73, 1024, 4096, 4097})
                assert(order.kth_smallest(rank) == a[rank - 1]);
        }
    }

    std::mt19937 rng(225126);
    for (std::size_t trial = 0; trial < 360; ++trial)
    {
        std::vector<std::int64_t> left(trial % 13), right(trial % 17);
        for (auto &value : left)
        {
            value = static_cast<std::int64_t>(rng() % 21) - 10;
        }
        for (auto &value : right)
        {
            value = static_cast<std::int64_t>(rng() % 21) - 10;
        }
        std::vector<std::int64_t> expected;
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            for (std::size_t j = i + 1; j < left.size(); ++j)
            {
                expected.push_back(left[i] * left[j]);
            }
        }
        check(sirkit::PairProductOrder(left), expected);
        if (trial % 5 == 0) right = left;
        expected.clear();
        for (const auto a : left)
        {
            for (const auto b : right)
            {
                expected.push_back(a * b);
            }
        }
        check(sirkit::PairProductOrder(left, right), expected);
    }

    constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
    constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
    {
        // -2^64, -2^63, -2^63, -1, 1, 2 and two products above INT64_MAX.
        const std::array<std::int64_t, 2> a{minimum, 1};
        const std::array<std::int64_t, 4> b{-1, 1, 2, minimum};
        const sirkit::PairProductOrder order(a, b);
        assert(order.count_below(minimum) == 1 && order.count_equal(minimum) == 2);
        assert(order.count_equal(0) == 0 && order.count_equal(1) == 1);
        assert(order.kth_smallest_fast(2) == minimum);
        assert(order.kth_largest_fast(6) == minimum);
        assert(order.kth_smallest_fast(4) == -1);
        assert(order.kth_largest_fast(3) == 2);
        for (auto rank : {1, 7, 8})
        {
            try
            {
                (void)order.kth_smallest_fast(rank);
                assert(false);
            }
            catch (const std::overflow_error &)
            {
            }
        }
        const std::array<std::int64_t, 2> c{4294967295LL, 4294967297LL};
        try
        {
            (void)sirkit::PairProductOrder(c).kth_largest_fast(1);
            assert(false);
        }
        catch (const std::overflow_error &)
        {
        }
        using sirkit::detail::product_grid_transposes;
        assert(product_grid_transposes(UINT32_MAX - 1, 1, 1, UINT32_MAX - 1) == std::make_pair(false, false));
        assert(product_grid_transposes(10, 1, 5, 2) == std::make_pair(true, true));
    }
    const std::array<std::int64_t, 4> extremes{minimum, 1, 2, -1};
    const sirkit::PairProductOrder products(extremes);
    assert(products.count_at_most(minimum) == 2);
    assert(products.kth_smallest(2) == minimum);
    assert(products.count_at_most(maximum) == 5);
    assert(sirkit::PairProductOrder(std::array{maximum, std::int64_t{1}}).kth_smallest(1) == maximum);
    assert(rank_overflows(minimum, 2));
    assert(rank_overflows(minimum, -1));
    assert(!rank_overflows(minimum, 0));

    sirkit::PairProductOrder original(std::array<std::int64_t, 2>{2, 3});
    auto moved = std::move(original);
    assert(original.size() == 0 && !original.kth_smallest(1));
    assert(original.count_at_most(maximum) == 0);
    original = moved;
    assert(original.kth_smallest(1) == 6);
    moved = std::move(original);
    assert(moved.kth_smallest(1) == 6 && original.size() == 0);

    using V = std::vector<std::int64_t>;
    const V base{-12, -6, -3, -1, 0, 1, 3, 5, 7, 9};
    for (int n : {15, 16, 17, 255, 256, 257, 4096})
    {
        V a(n);
        std::iota(a.begin(), a.end(), std::int64_t{1});
        const V b{1, 2, 10};
        for (const V &shorter : {V{1}, b, base})
        {
            const sirkit::PairProductOrder order(a, shorter);
            V sorted;
            for (auto x : a)
                for (auto y : shorter) sorted.push_back(x * y);
            std::sort(sorted.begin(), sorted.end());
            for (auto bound : {-200, -5, 0, 3, 51, 87, 250, 256, 4095, 4096})
            {
                const auto it = std::upper_bound(sorted.begin(), sorted.end(), bound);
                assert(order.count_at_most(bound) == std::uint64_t(it - sorted.begin()));
            }
            for (auto k : {std::size_t(1), sorted.size() / 2, sorted.size()})
                assert(order.kth_smallest(k) == sorted[k - 1]);
        }
    }
    assert(sirkit::PairProductOrder(V{1, maximum / 2, maximum - 1}).count_at_most(maximum) == 2);
    V huge{1, 3, 7, maximum / 2, maximum - 1};
    const sirkit::PairProductOrder square(huge, huge);
    const sirkit::PairProductOrder triangle(huge);
    assert(square.count_at_most(maximum) == 13);
    assert(triangle.count_at_most(maximum) == 5);
    assert(square.kth_smallest(1) == 1);
    assert(triangle.kth_smallest(1) == 3);
    assert(sirkit::PairProductOrder(huge, std::span(huge).first(1)).size() == huge.size());
    // Reusing a column keeps the diagonal and both orders, even after a move.
    {
        V a{-3, -2, 0, 1, 4};
        const V b = a;
        sirkit::PairProductOrder original(a, b);
        auto copy = original;
        original = sirkit::PairProductOrder(a);
        auto cartesian = std::move(copy);
        assert(copy.empty() && original.size() == 10);
        V expected;
        for (auto x : a)
            for (auto y : a) expected.push_back(x * y);
        check(cartesian, expected);
        a.back() = 5;
        check(cartesian, expected);
        const sirkit::PairProductOrder changed(a, b);
        assert(changed.kth_smallest_fast(1) == -15);
        assert(changed.kth_largest_fast(1) == 20);
    }
    // Two thin rectangles in opposite orientations. Their padded union
    // must retain the short dimension even when the other side is very long.
    {
        V a(10000, 100), b(10000, 200);
        a.front() = -3;
        b.back() = -4;
        const sirkit::PairProductOrder order(a, b);
        assert(order.kth_smallest_fast(9999) == -600);
        assert(order.kth_smallest_fast(10000) == -400);
        assert(order.kth_smallest_fast(19999) == 12);
        assert(order.kth_smallest_fast(20000) == 20000);
    }
    // Zeros occupy a long gap or trail the last nonzero value.
    for (int pos : {8, 19})
    {
        V a(20, 0);
        a[2] = -11;
        a[pos] = 13;
        a[6] = 1;
        const sirkit::PairProductOrder sparse(a);
        assert(sparse.count_equal(0) == 187);
        assert(sparse.kth_smallest_fast(1) == -143);
        assert(sparse.kth_smallest_fast(2) == -11);
        assert(sparse.kth_largest_fast(1) == 13);
    }
    for (V a : {V{-10, -3, 0, 0, 2, 5, 8}, V{8, 5, 2, 0, 0, -3, -10}})
    {
        const sirkit::PairProductOrder sorted(a);
        assert(sorted.kth_smallest_fast(1) == -80);
        assert(sorted.kth_largest_fast(1) == 40);
        assert(sorted.count_equal(0) == 11);
    }
    // A row cutoff that lies exactly between two triangular numbers.
    // Large sign groups also exercise the joined matrix after clipping.
    {
        V a(5000), b(5000);
        std::iota(a.begin(), a.end(), std::int64_t{1});
        std::iota(b.begin(), b.end(), std::int64_t{-2500});
        const sirkit::PairProductOrder triangle(a), cartesian(a, b), mixed(b);
        for (std::uint64_t k : {31, 32, 33, 511, 512, 513, 527, 528, 529, 10001, 6000000})
        {
            assert(triangle.kth_smallest_fast(k) == triangle.kth_smallest(k));
            assert(triangle.kth_largest_fast(k) == triangle.kth_largest(k));
            assert(cartesian.kth_smallest_fast(k) == cartesian.kth_smallest(k));
            assert(mixed.kth_largest_fast(k) == mixed.kth_largest(k));
        }
        std::fill(a.begin(), a.end(), 1000000);
        a.front() = 999999;
        const sirkit::PairProductOrder close(a);
        assert(close.kth_smallest_fast(4999) == 999999000000LL);
        assert(close.kth_smallest_fast(5000) == 1000000000000LL);
        const sirkit::PairProductOrder all(b, b);
        // A negative pair appears twice, whereas positive squares include
        // a diagonal. Both signs must work beyond the small-table cutoff.
        for (std::uint64_t k : {10999999, 11000000, 11000001, 15000000})
            assert(all.kth_smallest_fast(k) == all.kth_smallest(k));
        assert(all.kth_smallest_fast(10999999) == all.kth_smallest_fast(11000000));
        const sirkit::PairProductOrder skinny(a, V{2, 7});
        assert(skinny.kth_smallest_fast(499) == 2000000);
        assert(skinny.kth_smallest_fast(5001) == 6999993);
    }
    bool length_exception = false;
    try
    {
        sirkit::detail::check_pair_product_length(std::uint64_t{1} << 32);
    }
    catch (const std::length_error &)
    {
        length_exception = true;
    }
    assert(length_exception);
}
