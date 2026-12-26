// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Min_Sum_Subset_Convolution.cpp"
#include <algorithm>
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
using I64 = std::int64_t;
using Table = std::vector<I64>;
using Groups = std::vector<std::size_t>;
constexpr auto kMinimum = std::numeric_limits<I64>::min();
constexpr auto kMaximum = std::numeric_limits<I64>::max();

// 各費用を 2^32 で割った商と余りに分け、最後にまとめて繰り上げる。
// 高々16組なので、商の合計も余りの合計も int64_t に収まる。
using Exact = std::pair<I64, I64>;

Exact exact(I64 value)
{
    return {value >> 32, static_cast<std::uint32_t>(value)};
}

Exact sum(const Table &cost, const Groups &groups)
{
    I64 high = 0, low = 0;
    for (const auto mask : groups)
    {
        const auto [q, r] = exact(cost[mask]);
        high += q;
        low += r;
    }
    return {high + (low >> 32), static_cast<std::uint32_t>(low)};
}

// 次の要素を既存のどれかの組に入れるか、新たな組に入れるかで全分割を列挙する。
Exact enumerate(const Table &cost)
{
    auto best = exact(kMaximum);
    Groups groups;
    const auto visit = [&](const auto &self, std::size_t bit) -> void
    {
        if (bit == cost.size())
        {
            best = std::min(best, sum(cost, groups));
            return;
        }
        for (std::size_t i = 0; i < groups.size(); ++i)
        {
            groups[i] |= bit;
            self(self, bit * 2);
            groups[i] ^= bit;
        }
        groups.push_back(bit);
        self(self, bit * 2);
        groups.pop_back();
    };
    visit(visit, 1);
    return best;
}

void check(const Table &cost, Exact expected)
{
    const auto saved = cost;
    try
    {
        const auto result = sirkit::min_sum_set_partition(cost);
        assert(exact(result.cost) == expected);
        std::size_t used = 0;
        for (const auto mask : result.groups)
        {
            assert(mask != 0 && mask < cost.size() && (used & mask) == 0);
            used |= mask;
        }
        assert(used == cost.size() - 1);
        assert(sum(cost, result.groups) == expected);
    }
    catch (const std::overflow_error &)
    {
        assert(expected < exact(kMinimum));
    }
    assert(cost == saved);
}

void limits()
{
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto size : {0U, 3U, 5U})
    {
        try
        {
            static_cast<void>(sirkit::min_sum_set_partition(Table(size)));
            assert(false);
        }
        catch (const std::invalid_argument &)
        {
        }
    }
#endif
    check({kMinimum}, exact(0));
    check({kMinimum, kMaximum}, exact(kMaximum));
    check({kMaximum, kMinimum}, exact(kMinimum));
    // 部分集合では下限を割らず、最後の組を足すと初めて下限を割る。
    const Table overflow = {0, 0, 0, kMinimum, -1, 0, 0, 0};
    check(overflow, enumerate(overflow));
    // 先頭2要素の最適費用は下限未満。残りの1要素を含めると下限に戻る。
    Table cost(8, kMaximum);
    cost[1] = kMinimum;
    for (const auto extra : {I64{1}, kMaximum})
    {
        cost[2] = -extra;
        cost[4] = extra;
        check(cost, exact(kMinimum));
    }
    // 部分集合でも全体でも下限を割る。
    cost.resize(16, kMaximum);
    cost[8] = -1;
    check(cost, enumerate(cost));
    // 部分集合の最適分割が複数ある。復元の順や選んだ組は問わない。
    check({kMinimum, 1, 2, 3, -9, 0, 0, 0}, exact(-6));
}

void small_tables()
{
    // 3要素の空でない7集合に -1,0,1 の費用を与える全通り。
    for (int code = 0; code < 2187; ++code)
    {
        Table cost(8);
        int digits = code;
        for (std::size_t i = 1; i < cost.size(); ++i)
        {
            cost[i] = digits % 3 - 1;
            digits /= 3;
        }
        check(cost, enumerate(cost));
    }
    std::mt19937_64 random(20261226);
    for (unsigned n = 1; n <= 6; ++n)
    {
        Table cost(std::size_t{1} << n);
        for (int trial = 0; trial < 100; ++trial)
        {
            for (auto &x : cost)
            {
                x = trial % 2 == 0 ? static_cast<I64>(random() % 31) - 15 : static_cast<I64>(random());
            }
            check(cost, enumerate(cost));
        }
    }
}

void large_tables()
{
    // ビットが交互に並ぶ4組だけが負の費用を持ち、全て同時に採用できる。
    Table cost(1U << 16);
    for (const auto scale : {I64{1}, I64{1} << 20, I64{1} << 38})
    {
        for (std::size_t mask = 0; mask < cost.size(); ++mask)
        {
            cost[mask] = static_cast<I64>(mask % 97 + 1) * scale;
        }
        cost[0x1111] = -1 * scale;
        cost[0x2222] = -2 * scale;
        cost[0x4444] = -3 * scale;
        cost[0x8888] = -4 * scale;
        check(cost, exact(-10 * scale));
    }
    check(Table(1024, kMaximum), exact(kMaximum));
    check(Table(1024, 0), exact(0));
    // 256項同士の畳み込みで初めて下限を割り、残りを1組にすると下限に戻る。
    Table wide(1024, kMaximum);
    wide[1] = kMinimum;
    wide[256] = -1;
    wide[1023 ^ 257] = 1;
    check(wide, exact(kMinimum));
}
}

int main()
{
    limits();
    small_tables();
    large_tables();
}
