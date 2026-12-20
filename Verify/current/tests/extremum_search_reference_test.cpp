// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Extremum_Search.cpp"
#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>
#include <vector>

int main()
{
    using namespace sirkit;
    for (int n = 1, ways = 3; n <= 10; ++n, ways *= 3)
    for (int code = 0; code < ways; ++code)
    {
        int a[10], x = code;
        for (int i = 0; i < n; ++i, x /= 3) a[i] = x % 3;
        auto f = [&](std::int64_t i) { assert(i >= 0 && i < n); return a[i]; };
        for (auto p : {binary_local_minimum(n, f), interval_halving_local_minimum(n, f),
                       fibonacci_local_minimum(n, f)})
            assert((p == 0 || a[p] <= a[p - 1]) && (p + 1 == n || a[p] <= a[p + 1]));
        int comparisons = 0;
        auto [lo, hi] = cyclic_local_extrema(n, f, [&](int u, int v) { ++comparisons; return u < v; });
        assert(comparisons <= 2 * std::bit_width(unsigned(n - 1)));
        auto [high, low] = cyclic_local_extrema(n, f, std::greater<>{});
        int calls = 0;
        auto half = cyclic_interval_halving_local_minimum(n, [&](auto i) { ++calls; return f(i); });
        assert(calls <= 1 + 2 * std::bit_width(unsigned(n - 1)));
        for (int step : {1, n - 1})
        {
            for (auto p : {lo, low, half, cyclic_binary_local_minimum(n, f),
                           cyclic_fibonacci_local_minimum(n, f)})
                assert(f(p) <= f((p + step) % n));
            for (auto p : {hi, high, cyclic_binary_local_minimum(n, f, std::greater<>{})})
                assert(f(p) >= f((p + step) % n));
        }
    }
    for (int n = 1; n < 120; ++n)
    for (int p = 0; p < n; ++p)
    {
        for (int end = p; end < n; ++end)
        {
            auto valley = [&](auto i) { return std::max({p - i, i - end, std::int64_t{0}}); };
            assert(valley(ternary_unimodal_minimum(n, valley)) == 0);
        }
        std::vector<bool> used(n);
        assert(fibonacci_local_minimum(n, [&](std::int64_t i) {
            assert(!used.at(i));
            used[i] = true;
            return std::abs(i - p);
        }) == p);
    }
    constexpr auto big = std::numeric_limits<std::int64_t>::max();
    assert(fibonacci_local_minimum(big, [](auto i) { return i; }, std::greater<>{}) == big - 1);
    auto identity = [](auto i) { assert(i >= 0 && i < big); return i; };
    auto greater = std::greater<>{};
    assert(binary_local_minimum(big, identity, greater) == big - 1);
    assert(interval_halving_local_minimum(big, identity, greater) == big - 1);
    assert(ternary_unimodal_minimum(big, identity, greater) == big - 1);
    assert(cyclic_interval_halving_local_minimum(big, identity, greater) == big - 1);
    assert(cyclic_fibonacci_local_minimum(big, identity, greater) == big - 1);
    assert(cyclic_fibonacci_local_minimum(big, identity) == 0);
    int comparisons = 0;
    auto [low, high] = cyclic_local_extrema(big, identity, [&](auto x, auto y) {
        ++comparisons;
        return x < y;
    });
    assert(low == 0 && high == big - 1 && comparisons <= 126);
    auto f = [](double x) { return x; };
    for (double target : {-2., -1., 0., 0.9, 2.})
    for (int count : {0, 1, 5, 40, 200})
    {
        int calls = 0;
        auto [a, b] = ternary_search(-2., 2., [&](double x) {
            ++calls;
            return -std::abs(x - target);
        }, count, greater);
        assert(a <= target && target <= b && calls <= 2 * count);
        assert(b - a <= 4 * std::pow(2. / 3, count) + 1e-14);
        calls = 0;
        auto [l, r] = golden_section_search(-2., 2., [&](double x) {
            ++calls;
            return std::abs(x - target);
        }, count);
        assert(l <= target && target <= r && calls <= count + 1);
        assert(r - l <= 4 * std::pow(0.619, count) + 1e-14);
    }
    for (double x : {1., -1.})
    {
        const auto y = std::nextafter(x, 2.);
        (void)ternary_search(x, y, f);
        (void)ternary_search(x, std::nextafter(y, 2.), f);
        (void)golden_section_search(x, y, f);
        (void)golden_section_search(x, std::nextafter(y, 2.), f);
        (void)golden_section_search(x, x, f);
    }
#ifndef SKIP_RUNTIME_CHECKS
    auto reject = [](auto call) {
        try { call(); } catch (const std::invalid_argument &) { return; }
        assert(false);
    };
    reject([&] { binary_local_minimum(0, f); });
    reject([&] { interval_halving_local_minimum(0, f); });
    reject([&] { ternary_unimodal_minimum(0, f); });
    reject([&] { cyclic_binary_local_minimum(0, f); });
    reject([&] { cyclic_interval_halving_local_minimum(0, f); });
    reject([&] { cyclic_fibonacci_local_minimum(0, f); });
    reject([&] { ternary_search(2., 1., f); });
    reject([&] { ternary_search(0., 1., f, -1); });
    reject([&] { ternary_search(-INFINITY, 1.F, f); });
    reject([&] { ternary_search(0.F, INFINITY, f); });
    reject([&] { fibonacci_local_minimum(0, f); });
    reject([&] { cyclic_local_extrema(-1, f); });
    reject([&] { golden_section_search(2., 1., f); });
    reject([&] { golden_section_search(0., 1., f, -1); });
    reject([&] { golden_section_search(-INFINITY, 1.F, f); });
    reject([&] { golden_section_search(0.F, INFINITY, f); });
#endif
}
