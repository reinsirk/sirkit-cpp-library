// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_TEST_EMBEDDED_MATRIX
#include "../../../Algorithm/Sorted_Matrix_Selection.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <limits>
#include <numeric>
#include <random>
#include <string>
#include <vector>

namespace {
using U = std::uint64_t;

template<class T, class Less = std::less<>>
void check(std::size_t h, std::size_t w, std::vector<T> grid, Less less = {})
{
    const auto get = [&](std::size_t i, std::size_t j) -> T {
        assert(i < h && j < w);
        return grid[i * w + j];
    };
    std::vector<T> sorted(grid.begin(), grid.end());
    std::sort(sorted.begin(), sorted.end(), less);
    const U size = sorted.size();
    assert(!sirkit::sorted_matrix_select(h, w, size, get, less));
    assert(!sirkit::sorted_matrix_select(h, w, UINT64_MAX, get, less));
    auto one = [&](U k) {
        const T wanted = sorted[k];
        assert(sirkit::sorted_matrix_select(h, w, k, get, less) == wanted);
        const auto [l, r] = sirkit::sorted_matrix_equal_range(h, w, wanted, get, less);
        auto interval = std::equal_range(sorted.begin(), sorted.end(), wanted, less);
        assert(l == U(interval.first - sorted.begin()));
        assert(r == U(interval.second - sorted.begin()));
    };
    if (size <= 400)
    {
        for (U k = 0; k < size; ++k) one(k);
    }
    else
    {
        for (U k : {U(0), U(1), size / 8, size / 2 - 1, size / 2, size * 2 / 3, size - 2, size - 1})
            one(k);
    }
}
} // namespace

static void test_sorted_matrix_selection()
{
    int calls = 0;
    auto unused = [&](std::size_t, std::size_t) { return ++calls; };
    assert(!sirkit::sorted_matrix_select(0, 5, 0, unused));
    assert(!sirkit::sorted_matrix_select(22, 0, 0, unused));
    assert(sirkit::sorted_matrix_equal_range(0, 2, 1, unused) == std::make_pair(U{}, U{}));
#ifndef SKIP_RUNTIME_CHECKS
    if constexpr (sizeof(std::size_t) > 4)
    {
        for (int direction = 0; direction < 2; ++direction)
        {
            try
            {
                const std::size_t too_many = U(UINT32_MAX) + 1;
                (void)sirkit::sorted_matrix_select(direction ? too_many : 1, direction ? 1 : too_many, 0, unused);
                assert(false);
            }
            catch (const std::length_error &)
            {
            }
        }
    }
#endif
    assert(calls == 0);
    auto even = [](std::size_t i, std::size_t j) { return 2 * (i + j); };
    assert(sirkit::sorted_matrix_equal_range(3, 3, 3, even) == std::make_pair(U{3}, U{3}));
    assert(sirkit::sorted_matrix_equal_range(3, 3, 12, even) == std::make_pair(U{9}, U{9}));
    check<std::string>(2, 3, {"a", "c", "c", "b", "c", "z"});
    check<std::int64_t>(2, 2, {INT64_MAX, -1, 0, INT64_MIN}, std::greater<>{});
    check<bool>(2, 3, {false, false, true, false, true, true});
    for (const std::size_t width : {63, 64, 65})
    {
        std::vector<bool> grid(3 * width);
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t j = 0; j < width; ++j) grid[i * width + j] = i + j >= 32;
        check(3, width, grid);
        std::reverse(grid.begin(), grid.end());
        check(3, width, grid, std::greater<>{});
    }

    std::mt19937_64 rng(20261222);
    for (int h : {1, 2, 3, 4, 5, 7, 8, 9, 17, 33, 128, 159})
    {
        for (int w : {1, 2, 4, 5, 8, 15, 16, 17, 29, 64, 129, 257})
        {
            for (int bound : {1, 2, 1024})
            {
                std::vector<int> a(h * w);
                for (int i = 0; i < h; ++i)
                {
                    for (int j = 0; j < w; ++j)
                    {
                        const auto t = i * w + j;
                        a[t] = std::max(i ? a[t - w] : 0, j ? a[t - 1] : 0) + int(rng() % bound);
                    }
                }
                check(h, w, a);
                std::reverse(a.begin(), a.end());
                check(h, w, a, std::greater<>{});
            }
        }
    }
    // Anti-diagonals have a known length. Exercise the integer buckets both
    // with and without a shift, including a range crossing the sign bit.
    for (std::int64_t unit : {std::int64_t(1), std::int64_t(1) << 50})
    {
        constexpr U n = 2049;
        const auto at = [=](U i, U j) {
            return (std::int64_t(i + j) - std::int64_t(n - 1)) * unit;
        };
        for (U d : {n / 2, n - 2, n - 1})
        {
            const U first = d * (d + 1) / 2;
            const auto v = at(0, d);
            assert(sirkit::sorted_matrix_select(n, n, first, at) == v);
            assert(sirkit::sorted_matrix_select(n, n, first + d, at) == v);
            assert(sirkit::sorted_matrix_select(n, n, first + d + 1, at) == v + unit);
        }
    }
    // The matrix is only a callback. Even a dimension near 2^32 can be used.
    constexpr U side = UINT32_MAX, total = side * side;
    auto row_major = [](U i, U j) {
        assert(i < side && j < side);
        return i * side + j;
    };
    for (U k : {U(0), U(10), total - 20, total - 1})
        assert(sirkit::sorted_matrix_select(side, side, k, row_major) == k);
    for (U n : {U(32769), U(65536), side})
    {
        auto grid = [&](U i, U j) {
            assert(i < 3 && j < n);
            return 3 * j + i;
        };
        assert(sirkit::sorted_matrix_select(3, n, n + 3, grid) == n + 3);
    }
    // Force the deterministic pivot after exhausting the trial budget.
    std::vector<int> a(2037);
    std::iota(a.begin(), a.end(), 0);
    std::less<> less;
    for (int k : {0, 91, 1018, 2036})
    {
        std::shuffle(a.begin(), a.end(), rng);
        sirkit::detail::matrix_nth(a.begin(), a.end(), a.begin() + k, 0, less);
        assert(a[k] == k);
    }
}

#ifndef SIRKIT_TEST_EMBEDDED_MATRIX
int main()
{
    test_sorted_matrix_selection();
}
#endif
