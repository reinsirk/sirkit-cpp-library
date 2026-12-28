// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_EXTREMA_PARTITION_DEFINED
#include "../../../Algorithm/Extrema_Partition.cpp"
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using sirkit::minimum_extrema_partition;
using I = std::int64_t;
using Index = std::size_t;
using Values = std::vector<I>;
using Cuts = std::vector<Index>;
constexpr auto kMin = std::numeric_limits<I>::min();
constexpr auto kMax = std::numeric_limits<I>::max();
constexpr auto kUnlimited = std::numeric_limits<Index>::max();

// 2^32 を基数とする。小さな試験列では、全ての上位桁の和も int64_t に収まる。
struct Sum
{
    I high{}, low{};
    auto operator<=>(const Sum &) const = default;

    Sum &add(I x)
    {
        constexpr I base = I{1} << 32;
        high += x / base;
        low += x % base;
        if (low < 0)
        {
            --high;
            low += base;
        }
        if (low >= base)
        {
            ++high;
            low -= base;
        }
        return *this;
    }
};

struct Fee
{
    int kind;
    bool upper;

    I operator()(I x) const
    {
        switch (kind)
        {
        case 0:
            return upper ? x : ~x;
        case 1:
            return upper ? ~x : x;
        case 2:
            return upper ? x : 0;
        case 3:
            return upper ? -(x % 8) * (x % 8) : (x % 7) * (x % 7);
        case 4:
            return (upper ? x % 2 != 0 : x > 0) ? kMax : kMin;
        case 5:
            return upper ? 0 : -3;
        case 6:
            return x;
        default:
            return upper ? x % 5 : x % 2;
        }
    }
};

void check(const Values &a, Index shortest, Index longest, int kind = 0, I penalty = 1)
{
    const Fee upper{kind, true}, lower{kind, false};
    const Index n = a.size();
    std::vector<std::optional<Sum>> dp(n + 1);
    Cuts previous(n + 1);
    dp[0] = Sum{};
    // 全ての左端を右から調べる。等しい候補なら後から来た小さい左端に置き換える。
    for (Index r = 1; r <= n; ++r)
    {
        I high = kMin, low = kMax;
        for (Index j = r; j != 0 && r - j < longest;)
        {
            --j;
            high = std::max(high, a[j]);
            low = std::min(low, a[j]);
            if (r - j < shortest || !dp[j])
            {
                continue;
            }
            auto cost = *dp[j];
            cost.add(upper(high)).add(lower(low)).add(penalty);
            if (!dp[r] || cost <= *dp[r])
            {
                dp[r] = cost;
                previous[r] = j;
            }
        }
    }
    try
    {
        const auto actual = minimum_extrema_partition(a, shortest, longest, upper, lower, penalty);
        assert(actual.has_value() == dp[n].has_value());
        if (actual)
        {
            assert(Sum{}.add(actual->cost) == *dp[n]);
            Cuts wanted{n};
            while (wanted.back() != 0)
            {
                wanted.push_back(previous[wanted.back()]);
            }
            std::reverse(wanted.begin(), wanted.end());
            assert(actual->boundaries == wanted);
        }
    }
    catch (const std::overflow_error &)
    {
        assert(dp[n] && (*dp[n] < Sum{}.add(kMin) || Sum{}.add(kMax) < *dp[n]));
    }
}

template <class Error, class F>
void expect(F fn)
{
    try
    {
        fn();
        assert(false);
    }
    catch (const Error &)
    {
    }
}

void examples()
{
    constexpr int a[] = {1, 3, 6, 8, 9};
    const auto identity = std::identity{};
    const auto negate = std::negate<>{};
    const auto answer = minimum_extrema_partition(a, 2, 5, identity, negate);
    assert(answer && answer->cost == 5 && answer->boundaries == Cuts({0, 2, 5}));
    const std::array<std::uint32_t, 6> b{1, 4, 2, 8, 7, 9};
    assert(minimum_extrema_partition(std::span(b), 2, kUnlimited, identity, negate)->cost == 5);
    const auto tied = minimum_extrema_partition(Values(7, 3), 2, 3, identity, negate);
    assert(tied && tied->cost == 0 && tied->boundaries == Cuts({0, 2, 4, 7}));
    const auto two_parts = minimum_extrema_partition(Values(7, 3), 3, 4, identity, negate);
    assert(two_parts && two_parts->cost == 0 && two_parts->boundaries == Cuts({0, 3, 7}));
    const auto unbounded = minimum_extrema_partition(Values(7, 3), 3, kUnlimited, identity, negate);
    assert(unbounded && unbounded->cost == 0 && unbounded->boundaries == Cuts({0, 7}));
    check({10, 480, 10, 480, 480, 10, 480}, 2, 7);
    check({}, 1, 1);
    check({3}, 2, kUnlimited);
    check(Values(11, 7), 4, 5);
    check(Values(11, 7), 3, 5, 5);
    check({-3, 1, -3, 1, 8, -2, 6, -2, 0, 11}, 2, 6, 3, -12);
    check({1, 5, 2, 4, 1, 3, 3, 5, 2}, 1, 1, 1, -7);
    expect<std::invalid_argument>([&]
                                  {
                                      (void)minimum_extrema_partition(a, 0, 5, identity, negate);
                                  });
    expect<std::invalid_argument>([&]
                                  {
                                      (void)minimum_extrema_partition(a, 6, 5, identity, negate);
                                  });
    struct Huge
    {
        Index size() const
        {
            const volatile Index large = kUnlimited;
            return large;
        }
        I operator[](Index) const
        {
            assert(false);
            return 0;
        }
    };
    expect<std::length_error>([&]
                              {
                                  (void)minimum_extrema_partition(Huge{}, 1, kUnlimited, identity, negate);
                              });
    expect<std::domain_error>([&]
                              {
                                  auto reject = [](I x)
                                  {
                                      if (x == 6)
                                      {
                                          throw std::domain_error("fee");
                                      }
                                      return x;
                                  };
                                  (void)minimum_extrema_partition(a, 2, 5, reject, negate);
                              });
}

void limits()
{
    check({kMin}, 1, 1, 2, 0);
    check({kMax}, 1, 1, 2, 0);
    check({kMin}, 1, 1, 2, -1);
    check({kMax}, 1, 1, 2, 1);
    check({kMax}, 1, 1, 6, kMin); // MAX + MAX + MIN = MAX - 1
    check({kMin}, 1, 1, 6, kMax);
    check({kMax, kMax, kMin, kMin}, 1, 1, 2, 0);
    check({kMin, kMin, kMax, kMax}, 1, 1, 2, 0);
    check({kMax, kMin, kMax, kMin}, 1, 4);
    check({kMax, kMin}, 2, 2);
    check({kMax, kMax, kMin, kMin}, 2, 4);
    check({kMax, kMax, kMin, kMin}, 2, 4, 1);
    check({kMin, 0, 1, 0, kMax, 1}, 2, 4, 2, 0);
    check({kMin, kMax, 0, kMin, kMax, 0, kMin, kMax, 0}, 3, 4, 4, kMin);
}

void windows()
{
    Values a(257);
    for (Index i = 0; i < a.size(); ++i)
    {
        a[i] = static_cast<I>(i);
        if (i % 2)
        {
            a[i] = -a[i];
        }
        if (i % 33 < 2)
        {
            a[i] = i % 2 ? kMin : kMax;
        }
    }
    for (const Index limit : {31, 32, 33, 63, 64, 65, 128, 129, 257})
    {
        check(a, 1, limit);
        check(a, 2, limit, 1);
        check(a, 3, limit, 4, kMax);
        check(a, limit - 1, limit, 7, -2);
        check(Values(257, -8), 2, limit, 5, 3);
    }
    // 到達不能な接頭辞があっても、全体は分割できる。
    check(a, 32, 33, 3, 7);
    for (Index i = 0; i < a.size(); ++i)
    {
        a[i] = i < 128 ? kMax : kMin;
    }
    check(a, 1, 33, 2, 0);
    check(a, 2, 129);
    check(a, 32, 65);
    a[100] = 6;
    const auto reject = [](I x)
    {
        if (x == 6)
        {
            throw std::domain_error("fee");
        }
        return x;
    };
    expect<std::domain_error>([&]
                              {
                                  (void)minimum_extrema_partition(a, 2, 33, std::identity{}, reject);
                              });
}

void random_inputs()
{
    std::mt19937_64 gen(48027153);
    constexpr I extremes[]{kMin, kMin + 1, -3, -1, 0, 1, 3, kMax - 1, kMax};
    for (int t = 0; t < 1400; ++t)
    {
        const Index n = gen() % 72;
        const Index lo = 1 + gen() % (n / 3 + 1);
        const Index hi = lo + gen() % (n + 2);
        Values a(n);
        for (auto &x : a)
        {
            x = t % 3 == 0 ? extremes[gen() % 9] : static_cast<I>(gen() % 41) - 20;
        }
        const I penalty = t % 7 == 0 ? extremes[gen() % 9] : static_cast<I>(gen() % 27) - 13;
        check(a, lo, hi, t % 8, penalty);
    }
    for (const Index n : {31, 32, 33, 63, 64, 65, 127, 128, 129, 255, 256, 257, 513, 1023, 1024, 1025})
    {
        Values a(n);
        for (auto &x : a)
        {
            x = static_cast<I>(gen() % 2001) - 1000;
        }
        check(a, 2, kUnlimited);
        check(a, 3, 17, 3, -1);
        std::sort(a.begin(), a.end());
        check(a, 1, n, 1, -2);
        std::reverse(a.begin(), a.end());
        check(a, 32, 77, 7, 2);
        a.back() = kMax;
        check(a, 1, n, 0, 1);
    }
}
} // namespace

int main()
{
    examples();
    limits();
    windows();
    random_inputs();
}
