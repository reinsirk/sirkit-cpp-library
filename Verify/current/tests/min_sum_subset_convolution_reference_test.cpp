// SPDX-License-Identifier: CC0-1.0
#include "../../../Math/Min_Sum_Subset_Convolution.cpp"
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
using I64 = std::int64_t;
using Table = std::vector<I64>;
constexpr auto kMaximum = std::numeric_limits<I64>::max();
constexpr auto kMinimum = std::numeric_limits<I64>::min();

// 各要素を左右またはどちらにも入れない三通りで全探索する。
// 負方向にあふれる候補はない。正方向にあふれた候補は最小値にならない。
sirkit::MinSumSubsetResult enumerate(const Table &f, const Table &g)
{
    sirkit::MinSumSubsetResult answer{Table(f.size(), kMaximum), std::vector<std::size_t>(f.size(), f.size())};
    const auto visit = [&](const auto &self, std::size_t bit, std::size_t a, std::size_t b) -> void
    {
        if (bit == f.size())
        {
            if (f[a] > 0 && g[b] > kMaximum - f[a])
            {
                return;
            }
            const auto s = a | b;
            const auto candidate = f[a] + g[b];
            if (candidate < answer.values[s] || (candidate == answer.values[s] && a < answer.argmin[s]))
            {
                answer.values[s] = candidate;
                answer.argmin[s] = a;
            }
            return;
        }
        self(self, 2 * bit, a, b);
        self(self, 2 * bit, a | bit, b);
        self(self, 2 * bit, a, b | bit);
    };
    visit(visit, 1, 0, 0);
    return answer;
}

void compare(const Table &f, const Table &g)
{
    const auto saved_f = f, saved_g = g;
    const auto expected = enumerate(f, g);
    assert(sirkit::min_sum_subset_convolution(f, g) == expected.values);
    const auto actual = sirkit::min_sum_subset_convolution_with_argmin(f, g);
    assert(actual.values == expected.values);
    assert(actual.argmin == expected.argmin);
    assert(f == saved_f && g == saved_g);

    // AVX2対応CPUでも標準C++の経路を比べる。
    const auto plain = sirkit::detail::MinSumSubset::solve(f, g, true, false);
    assert(plain.values == expected.values && plain.argmin == expected.argmin);
    assert(sirkit::detail::MinSumSubset::solve(f, g, false, false).values == expected.values);
}

template <class Error>
void rejects(const Table &f, const Table &g)
{
    try
    {
        static_cast<void>(sirkit::min_sum_subset_convolution(f, g));
        assert(false);
    }
    catch (const Error &)
    {
    }
    try
    {
        static_cast<void>(sirkit::min_sum_subset_convolution_with_argmin(f, g));
        assert(false);
    }
    catch (const Error &)
    {
    }
}

void limits()
{
    compare({kMaximum}, {0});
    compare({kMinimum}, {0});
    rejects<std::overflow_error>({kMaximum}, {1});
    rejects<std::overflow_error>({kMinimum}, {-1});
    rejects<std::overflow_error>({0, kMinimum, 0, 0}, {0, 0, -1, 0});
}

void wide()
{
    // 正方向へあふれた候補は最小値を変えない。
    for (const auto n : {2U, 512U})
    {
        Table f(n, kMaximum), g(n, 1);
        f[0] = 0;
        g[1] = -1;
        const auto result = sirkit::min_sum_subset_convolution_with_argmin(f, g);
        assert(result.values == g);
        assert(result.argmin == std::vector<std::size_t>(n));
        assert(sirkit::min_sum_subset_convolution(f, g) == g);
    }
    // どちらの表の最小値も同じビットを含むため、同時には選べない。
    Table f(512, 0), g(512, 0);
    f[1] = kMinimum;
    g[1] = -1;
    compare(f, g);
    g[2] = -1;
    rejects<std::overflow_error>(f, g);

    // 差分の和も64ビットを超える。極値同士は必ずビット0で交わる。
    g[2] = 0;
    f[3] = kMaximum;
    g[3] = 1;
    compare(f, g);

    f.assign(512, kMaximum);
    g.assign(512, 1);
    rejects<std::overflow_error>(f, g);
    f[1] = kMaximum - 1;
    rejects<std::overflow_error>(f, g);
    g[1] = 2;
    rejects<std::overflow_error>(f, g);
    g.assign(512, 2);
    g[0] = 3;
    rejects<std::overflow_error>(f, g);
    f[1] = kMinimum;
    g[1] = -1;
    rejects<std::overflow_error>(f, g);
    compare(Table(512, kMinimum), Table(512, kMaximum));

    // 16・32ビット、binary64、64ビット整数で、加算が上下の端をまたぐ場合を調べる。
    for (const I64 gap : {I64{4}, I64{65536}, I64{1} << 40, I64{1} << 54})
    {
        f.assign(512, kMinimum + gap);
        g.assign(512, 0);
        f[1] = kMinimum;
        g[1] = -1;
        compare(f, g);
        g[2] = -1;
        rejects<std::overflow_error>(f, g);
        f.assign(512, kMaximum - gap);
        g.assign(512, 1);
        f[0] = kMaximum;
        g[1] = 0;
        rejects<std::overflow_error>(f, g);
        g.assign(512, gap + 1);
        g[1] = gap + 2;
        rejects<std::overflow_error>(f, g);
    }
}

void full_width()
{
    // S=1 では U=0 の和があふれ、U=1 の最小値と同じビット列になる。
    for (const auto size : {128U, 512U, 1024U})
    {
        Table f(size), g(size);
        f[0] = kMaximum - 1;
        f[1] = kMinimum;
        g[1] = 2;
        compare(f, g);
        compare(g, f);
        g[2] = -1;
        rejects<std::overflow_error>(f, g);
    }

    // S=515 の最良の上位は512。下位を試す途中の U=513 で正にあふれても、
    // 真の最小値 INT64_MIN を達成するのは U=515 だけ。
    {
        Table left(1024), right(1024);
        left[513] = kMaximum;
        left[515] = kMinimum;
        right[2] = 1;
        compare(left, right);
        compare(right, left);
    }

    // 同じ表の極値はビット0で交わり、実際に選べる和は全て範囲内。
    Table f(1024);
    f[1] = kMinimum;
    f[3] = kMaximum;
    f[513] = -1;
    compare(f, f);
    compare(f, Table(f));

    // S=3 では U=0 の和だけが上限を超え、U=1,2,3 は上限ちょうど。
    std::fill(f.begin(), f.end(), kMaximum);
    f[1] = f[2] = kMaximum - 1;
    f.back() = kMinimum;
    Table g(f.size(), 1);
    g[0] = 0;
    compare(f, g);
    compare(g, f);
    g[0] = 1;
    g[1] = 0;
    rejects<std::overflow_error>(f, g);
}

void boundaries()
{
    constexpr std::uint64_t kU16 = 65535, kU32 = 4294967295;
    constexpr auto kExact = (std::uint64_t{1} << 53) - 1;
    for (const auto bound : {kU16, kU16 >> 9, kU32, kU32 >> 9, kExact, kExact >> 9, std::uint64_t(-1) >> 9})
    {
        for (const auto width : {bound, bound + 1})
        {
            Table f(512, 0), g(512, 0);
            f.front() = kMinimum + static_cast<I64>(width - 1);
            f.back() = kMinimum;
            std::fill(f.begin() + 1, f.end() - 1, f.front());
            g.front() = 1;
            compare(f, g);
        }
    }
    Table f(1024, kMaximum - 1), g(1024, 1);
    f.back() = kMinimum;
    g.back() = 0;
    compare(f, g);
}

void equal_tables()
{
    // 512項の境界をまたぎ、前半・後半で異なる値を置く。別領域に複製しても同じ答えになる。
    for (const unsigned n : {9u, 10u, 11u})
    {
        Table f(std::size_t{1} << n);
        for (const I64 scale : {I64{1}, I64{1} << 10, I64{1} << 30, I64{1} << 44})
        {
            for (std::size_t i = 0; i < f.size(); ++i)
            {
                f[i] = (static_cast<I64>((17 * i) % 53) - 26) * scale;
            }
            compare(f, f);
            compare(f, Table(f));
            Table other = f;
            --other.back();
            compare(f, other);
        }
    }

    // S=3 では U=1,2 が同額で最小。2^53+1 を double に丸めると U=0 に化ける。
    Table f(1024, 0);
    f[1] = f[2] = f[3] = I64{1} << 42;
    f[0] = f[1] + 1;
    compare(f, f);
    assert(sirkit::min_sum_subset_convolution_with_argmin(f, f).argmin[3] == 1);
    // 費用だけでも 2^53+1 と 2^53 を区別する。
    f[0] = (I64{1} << 53) + 1;
    f[1] = f[0] + 1;
    Table g(f.size(), 0);
    g[2] = 1;
    compare(f, g);
}

void high_bits()
{
    // 全マスクで最後の候補が最適になる。左のマスクと費用の差分を一緒に格納できない。
    constexpr I64 kStep = 10000000000013;
    Table f(2048), g(2048);
    for (std::size_t i = 0; i < f.size(); ++i)
    {
        g[i] = static_cast<I64>(i) * kStep;
        f[i] = -g[i];
    }
    compare(f, g);
    compare(g, f);
    // 上位の異なる同額の候補があり、左の上位はゼロに限らない。
    std::copy_n(f.begin() + 512, 512, f.begin() + 1024);
    std::fill(f.begin() + 1536, f.end(), 0);
    std::fill(g.begin(), g.end(), 0);
    g[1] = kStep;
    compare(f, g);
    compare(f, f);
}

void random_tables()
{
    std::mt19937_64 random(234800199);
    for (unsigned n = 0; n <= 12; ++n)
    {
        const auto size = std::size_t{1} << n;
        for (const auto bound : {3, 4000, 1000000000})
        {
            Table f(size), g(size);
            for (auto *table : {&f, &g})
            {
                for (auto &x : *table)
                {
                    x = static_cast<I64>(random() % bound) - bound / 2;
                }
            }
            compare(f, g);
            compare(f, f);
            compare(f, Table(f));
            compare(f, Table(size, 1));
            compare(Table(size, -1), g);
            for (auto &x : f)
            {
                x *= 1000000;
            }
            compare(f, g);

            // 空の組を無料にすると、組数の上限を倍増して全体の最小分割費用を求められる。
            f[0] = 0;
            auto power = f;
            for (unsigned groups = 1; groups < n; groups *= 2)
            {
                power = sirkit::min_sum_subset_convolution(power, power);
            }
            assert(sirkit::min_sum_set_partition(f).cost == power.back());
        }
    }
}
}

int main()
{
#ifndef SKIP_RUNTIME_CHECKS
    rejects<std::invalid_argument>({}, {});
    rejects<std::invalid_argument>({1, 2}, {1});
    rejects<std::invalid_argument>({1, 2, 3}, {4, 5, 6});
#endif
    limits();
    wide();
    full_width();
    boundaries();
    equal_tables();
    high_bits();
    random_tables();
}
