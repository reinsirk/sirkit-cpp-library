// SPDX-License-Identifier: CC0-1.0
#include "../../../Algorithm/Isotonic_Regression.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <list>
#include <stdexcept>
#include <vector>

namespace
{
using Order = sirkit::IsotonicOrder;
using Values = std::vector<std::int64_t>;
using Result = sirkit::IsotonicL1Result;
using sirkit::isotonic_regression_l1;

template <class R>
concept CanFit = requires(const R &r) { isotonic_regression_l1(r); };

template <class W>
concept CanWeight = requires(const Values &v, const W &w) { isotonic_regression_l1(v, w); };

static_assert(CanFit<std::vector<std::uint32_t>> && CanWeight<std::array<int, 2>>);
static_assert(!CanFit<std::vector<double>> && !CanFit<std::vector<std::uint64_t>>);
static_assert(!CanWeight<std::vector<double>> && !CanWeight<std::vector<std::uint64_t>>);

void Expect(const Result &result, std::uint64_t cost, const Values &values)
{
    assert(result.cost == cost);
    assert(result.values == values);
}

template <class Exception, class F>
void Fails(F f)
{
    try
    {
        f();
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

// [-1,1]の外へはみ出す値は端点まで寄せれば必ず改善する。範囲内の全ての単調列を調べる。
void Exhaust(const Values &values, const Values &weights, Order order)
{
    const bool up = order == Order::nondecreasing;
    Result best{UINT64_MAX, {}};
    Values candidate(values.size());
    auto visit = [&](auto &&self, std::size_t i, int low, std::uint64_t cost) -> void {
        if (i == values.size())
        {
            if (cost < best.cost)
            {
                best = {cost, candidate};
            }
            else if (cost == best.cost)
            {
                for (std::size_t j = 0; j < i; ++j)
                {
                    best.values[j] = up ? std::min(candidate[j], best.values[j]) : std::max(candidate[j], best.values[j]);
                }
            }
            return;
        }
        for (int v = low; v <= 1; ++v)
        {
            candidate[i] = up ? v : -v;
            auto d = std::max(candidate[i], values[i]) - std::min(candidate[i], values[i]);
            self(self, i + 1, v, cost + static_cast<std::uint64_t>(d * weights[i]));
        }
    };
    visit(visit, 0, -1, 0);
    Expect(isotonic_regression_l1(values, weights, order), best.cost, best.values);
    if (std::ranges::find(weights, 2) == weights.end())
    {
        Expect(isotonic_regression_l1(values, order), best.cost, best.values);
    }
}

void SmallCases()
{
    int cases = 1;
    for (int n = 0; n <= 5; ++n)
    {
        for (int code = 0; code < cases; ++code)
        {
            Values a(n), w(n);
            int v = code;
            for (int i = 0; i < n; ++i)
            {
                a[i] = v % 3 - 1;
                w[i] = (v % 6) / 3 + 1;
                v /= 6;
            }
            Exhaust(a, w, Order::nondecreasing);
            Exhaust(a, w, Order::nonincreasing);
        }
        cases *= 6;
    }
}

void Boundaries()
{
    constexpr auto low = std::numeric_limits<std::int64_t>::min();
    constexpr auto high = std::numeric_limits<std::int64_t>::max();
    constexpr auto down = Order::nonincreasing;
    Expect(isotonic_regression_l1(Values{high, low}), UINT64_MAX, {low, low});
    Expect(isotonic_regression_l1(Values{low, high}, down), UINT64_MAX, {high, high});
    Expect(isotonic_regression_l1(Values{high, high, high}, Values{high, high, high}), 0, {high, high, high});
    Expect(isotonic_regression_l1(Values{3, 1, 3, 2}, Values{high, high, 1, 1}), UINT64_MAX, {1, 1, 2, 2});
    Expect(isotonic_regression_l1(Values{0, 0, 0, 1}, Values{high, high, high, high}, down), high, {0, 0, 0, 0});
    Expect(isotonic_regression_l1(std::list<short>{5, 6, 7, 3}, std::array<unsigned, 4>{1, 2, 3, 5}),
           18, {5, 5, 5, 5});
    Expect(isotonic_regression_l1(std::vector<bool>{true, false, true}), 1, {0, 0, 1});
    Fails<std::overflow_error>([&] { (void)isotonic_regression_l1(Values{high, low}, Values{2, 2}); });
    Fails<std::overflow_error>([&] { (void)isotonic_regression_l1(Values{high, low, high, low}); });
    Fails<std::overflow_error>([&] { (void)isotonic_regression_l1(Values{3, 1, 3, 2}, Values{high, high, 2, 2}); });
#ifndef SKIP_RUNTIME_CHECKS
    Fails<std::invalid_argument>([] { (void)isotonic_regression_l1(Values{1}, Values{}); });
    Fails<std::invalid_argument>([] { (void)isotonic_regression_l1(Values{1, 2}, Values{1, 0}); });
    Fails<std::invalid_argument>([] { (void)isotonic_regression_l1(Values{1}, Values{-1}); });
#endif
}
}

int main()
{
    SmallCases();
    Boundaries();
}
