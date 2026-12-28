// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Isotonic_Regression.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <list>
#include <random>
#include <ranges>
#include <stdexcept>
#include <utility>
#include <vector>
#include <boost/multiprecision/cpp_int.hpp>

namespace
{
using I = std::int64_t;
using Big = boost::multiprecision::int256_t;
using F = long double;
using Order = sirkit::IsotonicOrder;
using sirkit::IntegerPAVA;
using sirkit::isotonic_regression;
using sirkit::PAVA;

constexpr auto kDown = Order::nonincreasing;
constexpr auto kUp = Order::nondecreasing;
constexpr I kMin = std::numeric_limits<I>::min();
constexpr I kMax = std::numeric_limits<I>::max();

template <class V, class W>
concept Accepts = requires(IntegerPAVA &p, V a, W w) { p.push(a, w); };
static_assert(!Accepts<F, int> && !Accepts<int, std::uint64_t> && Accepts<int, unsigned>);
static_assert(std::same_as<decltype(isotonic_regression(std::array{1, 2})), IntegerPAVA>);
static_assert(std::same_as<decltype(isotonic_regression(std::array{1.0})), PAVA>);
static_assert(std::same_as<decltype(isotonic_regression(std::array{1}, std::array{0.2})), PAVA>);

template <class Ex, class Fun>
void rejects(Fun f)
{
    try
    {
        f();
        assert(false);
    }
    catch (const Ex &)
    {
    }
}

bool close(F a, F b)
{
    return std::abs(a - b) <= 8 * std::numeric_limits<F>::epsilon() * std::max(F(1), std::abs(b));
}

// 単調性に加え、ブロックごとの重み付き残差の和と、途中で区切ったときの符号を独立に調べる。
void check_integer(const std::vector<I> &x, const std::vector<I> &w, Order order)
{
    const auto fit = isotonic_regression(x, w, order);
    const auto values = fit.fitted_values();
    assert(fit.size() == x.size() && values.size() == x.size());
    Big last_sum = 0;
    I last_weight = 0;
    std::size_t next = 0;
    for (const auto &block : fit.blocks())
    {
        const auto [q, r] = block.quotient_remainder();
        assert(block.first == next && next < block.last && block.last <= x.size());
        assert(0 <= r && r < block.weight);
        const Big sum = Big(q) * block.weight + r;
        if (next)
        {
            const Big delta = sum * last_weight - last_sum * block.weight;
            assert(order == kUp ? delta > 0 : delta < 0);
        }
        Big s = 0;
        I t = 0;
        const auto reference = sum.convert_to<F>() / block.weight;
        assert(close(block.mean(), reference));
        for (; next < block.last; ++next)
        {
            s += Big(x[next]) * w[next];
            t += w[next];
            const Big diff = s * block.weight - sum * t;
            assert(order == kUp ? diff >= 0 : diff <= 0);
            assert(close(values[next], reference));
            if (next)
            {
                assert(order == kUp ? values[next - 1] <= values[next] : values[next - 1] >= values[next]);
            }
        }
        assert(t == block.weight && s == sum);
        last_sum = sum;
        last_weight = t;
    }
    assert(next == x.size());
}

void weighted_cases()
{
    for (const auto order : {kDown, kUp})
    {
        check_integer({}, {}, order);
        check_integer({kMin, kMax}, {1, 1}, order);
        check_integer({kMin, kMax, kMin}, {kMax / 2, 1, kMax / 2}, order);
        check_integer({kMax, kMin, kMax}, {kMax / 2, 1, kMax / 2}, order);
        check_integer({kMax, kMax, 0, kMin, kMin}, {1, 1, 1, 1, 1}, order);
        check_integer({kMax, 0, kMin}, {2, 1, 2}, order);
        check_integer({kMax - 1, kMax, kMax, kMax - 1}, {kMax / 4, 3, kMax / 4, 1}, order);
        check_integer({kMin, kMin, kMin + 1, kMin}, {2, 1, kMax / 4, kMax / 4}, order);
        check_integer({0, -1, 1}, {kMax - 2, 1, 1}, order);
        check_integer({0, 1, -1}, {kMax - 2, 1, 1}, order);
        // 二つの平均の差は約2^-124。long doubleへの変換後に比較してはいけない。
        const I m = kMax / 2;
        check_integer({1, 0, 1, 0}, {1, m - 1, 1, m - 2}, order);
        check_integer({0, 1, 0, 1}, {m - 2, 1, m - 1, 1}, order);
    }
    std::mt19937_64 gen(341);
    for (int i = 0; i < 2800; ++i)
    {
        const std::size_t n = 1 + gen() % 24;
        std::vector<I> a(n), w(n);
        for (std::size_t j = 0; j < n; ++j)
        {
            const auto v = I(gen());
            a[j] = (i % 3 == 0 ? v : v % 13);
            w[j] = (i % 5 == 0 ? I(gen() % (kMax / n)) + 1 : I(gen() % 10) + 1);
        }
        check_integer(a, w, i & 1 ? kUp : kDown);
    }
}

// 末尾が最大の接尾辞平均（非増加なら最小）になることを各pushの直後に試す。
void all_prefixes()
{
    for (int mask = 0; mask < 7776; ++mask)
    {
        std::array<int, 5> x{}, w{};
        int m = mask;
        for (int j = 0; j < 5; ++j, m /= 6)
        {
            x[j] = m % 3 - 1;
            w[j] = 1 + (m / 3) % 2;
        }
        for (auto order : {kDown, kUp})
        {
            PAVA fit(order);
            IntegerPAVA exact(order);
            fit.reserve(x.size());
            for (int i = 0; i < 5; ++i)
            {
                fit.push(x[i], w[i]);
                exact.push(x[i], w[i]);
                int s = 0, t = 0;
                F best = x[i];
                for (int j = i; j >= 0; --j)
                {
                    s += x[j] * w[j];
                    t += w[j];
                    best = order == kUp ? std::max(best, F(s) / t) : std::min(best, F(s) / t);
                }
                assert(close(fit.blocks().back().mean(), best));
                assert(close(exact.blocks().back().mean(), best));
            }
            assert(fit.size() == x.size() && fit.blocks().size() == exact.blocks().size());
            assert(fit.fitted_values() == exact.fitted_values());
        }
    }
}

template <class Fit>
void ownership()
{
    Fit a(kDown);
    assert(a.empty() && a.size() == 0 && a.fitted_values().empty());
    a.push(1);
    a.push(4, 2);
    assert(a.blocks().size() == 1 && a.blocks()[0].weight == 3);
    Fit b(a);
    a.push(0);
    assert(b.size() == 2);
    b = a;
    Fit c(std::move(b));
    assert(b.empty() && c.size() == 3);
    b.push(2);
    b = std::move(c);
    auto *self = &b;
    b = std::move(*self);
    assert(b.size() == 3 && c.empty());
    b.push(6, 2);
    assert(b.blocks().size() == 1 && b.blocks()[0].mean() == 3.5L);
    const auto kept = std::move(b).blocks();
    assert(b.empty() && kept.size() == 1 && kept[0].last == 4);
    a.clear();
    a.push(0);
    a.push(3);
    assert(a.blocks().size() == 1);
}

void boundaries()
{
    const auto fit = isotonic_regression(std::list<int>{3, 1, 4, 2});
    assert((fit.fitted_values() == std::vector<F>{2, 2, 3, 3}));
    const auto floats = isotonic_regression(std::array{2.0, -1.0, -1.0, 0.0});
    assert(floats.blocks().size() == 1 && floats.blocks()[0].mean() == 0);
    const auto mixed = isotonic_regression(std::array{1, 3}, std::array{0.25F, 0.75F}, kDown);
    assert(mixed.blocks().size() == 1 && mixed.blocks().back().mean() == 2.5L);
    const auto b = isotonic_regression(std::array{-3, -1}, kDown).blocks();
    assert(b.size() == 1 && b[0].mean() == -2);
    const F high = std::numeric_limits<F>::max(), low = std::numeric_limits<F>::min();
    PAVA p;
    p.push(high, 2);
    p.push(-high, 2);
    assert(p.blocks()[0].mean() == 0);
    p.clear();
    p.push(high, 2);
    p.push(-high, 4);
    assert(close(p.blocks()[0].mean(), -high / 3));
    p.clear();
    p.push(4, high);
    p.push(1);
    assert(p.blocks()[0].mean() == 4);
    p.clear();
    p.push(low, low);
    p.push(0, low);
    assert(p.blocks().back().mean() == low / 2);
    p.clear();
    p.push(0, high);
    rejects<std::overflow_error>([&] { p.push(0, high); });
    assert(p.size() == 1 && p.blocks().front().weight == high);
    IntegerPAVA exact;
    exact.push(2, kMax - 1);
    exact.push(3);
    rejects<std::overflow_error>([&] { exact.push(-2); });
    assert(exact.size() == 2 && exact.blocks().size() == 2 && exact.blocks()[1].mean() == 3);
    rejects<std::length_error>([] { (void)sirkit::detail::pava_next_size(std::numeric_limits<std::size_t>::max()); });
#ifndef SKIP_RUNTIME_CHECKS
    const auto inf = std::numeric_limits<F>::infinity();
    rejects<std::invalid_argument>([&] { p.push(inf); });
    rejects<std::invalid_argument>([&] { p.push(0, inf); });
    rejects<std::invalid_argument>([&] { p.push(std::numeric_limits<F>::quiet_NaN()); });
    rejects<std::invalid_argument>([&] { p.push(0, 0); });
    rejects<std::invalid_argument>([&] { exact.push(5, -1); });
    rejects<std::invalid_argument>([] { (void)isotonic_regression(std::array{1, 2}, std::array{1}); });
    assert(p.size() == 1 && exact.size() == 2);
#endif
}
}

int main()
{
    // ref_view 経由では、constな範囲でも要素参照が bool の代理オブジェクトになる。
    std::vector<bool> bits{true, false}, unit{true, true};
    const auto values = std::views::all(bits);
    const auto weights = std::views::all(unit);
    const std::vector<F> half{0.5L, 0.5L};
    assert(isotonic_regression(values).fitted_values() == half);
    assert(isotonic_regression(values, weights).fitted_values() == half);
    assert(isotonic_regression(values, kDown).blocks().size() == 2);
    assert(sirkit::isotonic_regression_l1(values, weights).cost == 1);
    const std::vector<F> sorted{-1.25L, 0.0L, 2.5L};
    assert(isotonic_regression(sorted).fitted_values() == sorted);
    const auto equal = isotonic_regression(std::array{2.L, -1.L, -1.L, 0.L});
    assert(equal.blocks().size() == 1 && equal.blocks().front().mean() == 0);
    ownership<PAVA>();
    ownership<IntegerPAVA>();
    boundaries();
    weighted_cases();
    all_prefixes();
}
