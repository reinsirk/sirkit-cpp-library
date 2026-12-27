// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_RANGE_KNAPSACK_DEFINED
#include "../../../Algorithm/Range_Knapsack.cpp"
#endif
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using Items = std::vector<sirkit::RangeKnapsackItem>;
using Queries = std::vector<sirkit::RangeKnapsackQuery>;
using Answers = std::vector<std::int64_t>;

// 小さな区間で全ての部分集合を試す。重さは残り容量から引く。
std::int64_t exhaustive(const Items &items, sirkit::RangeKnapsackQuery query)
{
    const auto [left, right, capacity] = query;
    std::int64_t best = 0;
    for (unsigned mask = 1; mask < (1U << (right - left)); ++mask)
    {
        auto remaining = capacity;
        std::int64_t total = 0;
        for (auto i = left; i < right; ++i)
        {
            if ((mask >> (i - left)) & 1U)
            {
                if (items[i].weight > remaining)
                {
                    total = 0;
                    break;
                }
                remaining -= items[i].weight;
                total += items[i].value;
            }
        }
        best = std::max(best, total);
    }
    return best;
}

template <class Exception>
void expect_error(const Items &items, const Queries &queries)
{
    try
    {
        (void)sirkit::range_knapsack(items, queries);
        assert(false);
    }
    catch (const Exception &)
    {
    }
}

void check_small()
{
    std::mt19937 random(426);
    for (std::size_t n = 0; n <= 11; ++n)
    {
        for (int trial = 0; trial < 35; ++trial)
        {
            Items items(n);
            for (auto &[weight, value] : items)
            {
                weight = random() % 7;
                value = static_cast<int>(random() % 23) - 5;
            }
            Queries queries;
            for (std::size_t left = 0; left <= n; ++left)
            {
                for (auto right = left; right <= n; ++right)
                {
                    queries.push_back({left, right, random() % 21});
                }
            }
            queries.push_back({0, n, 0});
            queries.push_back({0, n, 0});
            std::shuffle(queries.begin(), queries.end(), random);
            const auto result = sirkit::range_knapsack(items, queries);
            assert(result.size() == queries.size());
            for (std::size_t i = 0; i < result.size(); ++i)
            {
                assert(result[i] == exhaustive(items, queries[i]));
            }
        }
    }
}

void check_boundaries()
{
    using sirkit::range_knapsack;
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    constexpr auto kHuge = std::numeric_limits<std::size_t>::max();
    assert(range_knapsack({}, {}).empty());
    assert(range_knapsack({}, Queries{{0, 0, kHuge}}) == Answers{0});
    const Items mixed{{0, kMin}, {0, 4}, {0, 8}, {kHuge, 9}, {1, -1}};
    assert(range_knapsack(mixed, Queries{{0, 5, 0}, {1, 3, kHuge}, {3, 4, kHuge}, {0, 5, kHuge - 1}}) == Answers({12, 12, 9, 12}));
    assert(range_knapsack(mixed, Queries{{0, 0, 0}, {3, 4, 0}, {4, 5, 1}}) == Answers({0, 0, 0}));
    // 表を確保できない容量でも、区間に入る正の価値の品物をすべて選べる。
    const Items heavy{{kHuge, 9}, {kHuge - 1, 4}, {1, 6}, {kHuge, -7}, {0, 5}};
    assert(range_knapsack(heavy, Queries{{1, 5, kHuge}, {2, 5, 1}, {0, 5, 0}}) == Answers({15, 11, 5}));
    // 累積和が何度か桁上がりしても、差が表す区間だけを判定する。
    const Items carries{{0, kMax}, {0, kMax}, {0, 3}, {0, 5}, {0, kMax}, {0, kMax}, {2, 9}, {0, 6}};
    assert(range_knapsack(carries, Queries{{2, 4, 0}, {2, 4, 1}, {6, 8, 0}, {6, 8, 2}}) == Answers({8, 8, 6, 15}));
    expect_error<std::overflow_error>(carries, {{0, 8, 0}});
    expect_error<std::overflow_error>({{kHuge, kMax}, {0, 1}}, {{0, 2, kHuge}});
    // 共有する表の未使用の容量で合計が上限を超えても、実際の答えは収まる。
    const Items large{{1, kMax}, {1, 1}, {2, kMax}, {1, 1}};
    assert(range_knapsack(large, Queries{{0, 4, 1}, {1, 3, 2}}) == Answers({kMax, kMax}));
    assert(range_knapsack(Items{{0, kMax - 1}, {0, 1}}, Queries{{0, 2, 0}}) == Answers{kMax});
    expect_error<std::overflow_error>({{0, kMax}, {0, 1}}, {{0, 2, 0}});
    expect_error<std::overflow_error>({{1, kMax}, {1, 1}, {2, 5}}, {{0, 3, 2}});
    expect_error<std::overflow_error>({{0, 1}, {0, 0}, {0, kMax}, {0, kMax}}, {{0, 4, 0}});
    expect_error<std::overflow_error>({{2, 4}, {2, 3}, {0, kMax}, {1, 1}}, {{0, 4, 1}});
    expect_error<std::length_error>({{kHuge, 1}, {1, 1}}, {{0, 2, kHuge}});
#ifndef SKIP_RUNTIME_CHECKS
    expect_error<std::out_of_range>(mixed, {{0, 5, 1}, {3, 2, 0}});
    expect_error<std::out_of_range>(mixed, {{0, 6, 0}});
#endif
}

void check_widths()
{
    // 重さ0、容量より重い品物、価値0以下を混ぜ、切り替え境界や4の倍数以外の幅も試す。
    const Items items{{0, 8}, {17, 5}, {1, -3}, {13, 44}, {1, 9}, {0, 0}, {6, 3}, {4, 2}, {18, 14}};
    Queries queries;
    Answers expected;
    for (std::size_t capacity = 5; capacity <= 33; ++capacity)
    {
        for (std::size_t left = 0; left <= 5; ++left)
        {
            for (std::size_t right = 6; right <= items.size(); ++right)
            {
                queries.push_back({left, right, capacity});
                expected.push_back(exhaustive(items, queries.back()));
            }
        }
    }
    assert(sirkit::range_knapsack(items, queries) == expected);
    for (const auto capacity : {6U, 7U, 8U, 30U, 31U, 32U})
    {
        const Queries one{{0, items.size(), capacity}};
        assert(sirkit::range_knapsack(items, one) == Answers{exhaustive(items, one.front())});
    }
    // 総和がちょうどINT64_MAXのケースと、それを超えるが各照会は収まるケース。
    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    for (const auto value : {kMax - 3, kMax})
    {
        const Items large{{17, value}, {1, 1}, {18, 2}};
        assert(sirkit::range_knapsack(large, Queries{{0, 3, 16}, {0, 3, 17}, {1, 3, 18}}) == Answers({1, value, 2}));
    }
}

void check_many_ranges()
{
    constexpr std::size_t kN = 20'000;
    constexpr std::int64_t kValue = 1'000'000'000;
    const Items items(kN, {1, kValue});
    Queries queries;
    Answers expected;
    for (std::size_t i = 0; i < kN; ++i)
    {
        for (std::size_t length = 0; length < 10; ++length)
        {
            const auto right = std::min(kN, i + length);
            const auto capacity = (i * 37 + length) % 501;
            queries.push_back({i, right, capacity});
            expected.push_back(kValue * static_cast<std::int64_t>(std::min(right - i, capacity)));
        }
    }
    queries.push_back({0, kN, 500});
    expected.push_back(500 * kValue);
    assert(sirkit::range_knapsack(items, queries) == expected);
}
} // namespace

int main()
{
    check_small();
    check_boundaries();
    check_widths();
    check_many_ranges();
}
