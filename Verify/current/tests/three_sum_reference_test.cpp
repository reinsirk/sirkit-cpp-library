// SPDX-License-Identifier: CC0-1.0
#ifndef THREE_SUM_HEADER
#define THREE_SUM_HEADER "../../../Algorithm/Three_Sum.cpp"
#endif
#include THREE_SUM_HEADER
#include THREE_SUM_HEADER
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <random>
#include <vector>

namespace
{
using I = std::int64_t;
constexpr auto kLow = std::numeric_limits<I>::min();
constexpr auto kHigh = std::numeric_limits<I>::max();

void check(bool ok)
{
    if (!ok)
    {
        std::abort();
    }
}

// 異符号の2項があれば先に足す。同符号しか残らないときの桁あふれは不一致。
bool matches(I a, I b, I c, I target)
{
    if ((a < 0) == (b < 0))
    {
        std::swap(b, c);
    }
    const auto fits = [](I x, I y)
    {
        return y < 0 ? x >= kLow - y : x <= kHigh - y;
    };
    return fits(a, b) && fits(a + b, c) && a + b + c == target;
}

void verify(const std::vector<I> &a, I target, bool expected)
{
    const auto before = a;
    const auto indices = sirkit::three_sum_indices(a, target);
    check(indices.has_value() == expected);
    check(sirkit::has_three_sum(a, target) == expected);
    if (indices)
    {
        const auto [i, j, k] = *indices;
        check(i < j && j < k && k < a.size());
        check(matches(a[i], a[j], a[k], target));
    }
    check(a == before);
}

void compare(const std::vector<I> &a, I target)
{
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        for (auto j = i + 1; j < a.size(); ++j)
        {
            for (auto k = j + 1; k < a.size(); ++k)
            {
                if (matches(a[i], a[j], a[k], target))
                {
                    verify(a, target, true);
                    return;
                }
            }
        }
    }
    verify(a, target, false);
}

void enumerate(std::vector<I> &a)
{
    for (I target = -7; target <= 7; ++target)
    {
        compare(a, target);
    }
    if (a.size() < 8)
    {
        for (auto x = a.empty() ? I{-2} : a.back(); x <= 2; ++x)
        {
            a.push_back(x);
            enumerate(a);
            a.pop_back();
        }
    }
}

void check_table()
{
    // 通常の値は16で割って0,1。例外の値（余り4）を使わないと余り8,12にはならない。
    for (const auto scale : {I{1}, I{1000000000}})
    {
        std::vector<I> a;
        for (I i = 0; i < 1024; ++i)
        {
            a.push_back((16 * i + (i % 2)) * scale);
            a.push_back((16 * i + (1 - i % 2)) * scale);
        }
        verify(a, 16 * 1500 * scale + 7, false);
        verify(a, (16 * 1500 + 7) * scale, false);
        const auto special = (16 * 500 + 4) * scale;
        for (int copies = 1; copies <= 4; ++copies)
        {
            a.push_back(special);
            verify(a, 2 * special + 16 * 750 * scale, copies >= 2);
            verify(a, 2 * special + 16 * 125 * scale, copies >= 2);
            verify(a, 3 * special, copies >= 3);
        }
    }
}

void check_dense()
{
    std::vector<I> a(256, -8);
    verify(a, -24, true);
    verify(a, -25, false);
    verify(a, -23, false);
    a[0] = 3;
    verify(a, -24, true);
    verify(a, -13, true);
    verify(a, -2, false);
    verify(a, 9, false);
    a[1] = 3;
    verify(a, -2, true);
    verify(a, 9, false);
    a[2] = 3;
    verify(a, 9, true);
    a[3] = 5;
    verify(a, 0, true);
    verify(a, -1, false);

    a.clear();
    for (I i = 0; i < 512; ++i)
    {
        a.push_back(8 * i);
        a.push_back(8 * i + 1);
    }
    verify(a, 6142, false);
    a.push_back(kLow);
    a.push_back(kHigh);
    verify(a, 2044, false);
    verify(a, 2047, true);
}
} // namespace

int main()
{
    std::vector<I> a;
    enumerate(a);
    check(!sirkit::has_three_sum(a));
    check(!sirkit::three_sum_indices(a));
    verify({kLow, 1, kHigh}, 0, true);
    verify({kLow, kLow, 0}, 0, false);
    verify({kHigh, kHigh, 2}, 0, false);
    verify({kLow, -1, 1}, kLow, true);
    verify({kHigh, kHigh, -kHigh}, kHigh, true);
    verify({kLow, 0, kHigh, -1, 1}, -2, true);
    verify({kHigh, kHigh, kHigh}, kHigh - 2, false);
    verify({kLow, kLow, kLow}, kLow, false);
    for (const I width : {4194303, 4194304, 4194305})
    {
        compare({0, 1, 3, width - 1, width}, width + 2);
        compare({0, 1, 3, width - 1, width}, width + 3);
        // 変換長の上限付近。幅が大きいので表を確保する必要はない。
        a.clear();
        for (I i = 0; i < 127; ++i)
        {
            a.push_back(65536 * (i / 2) + i % 2);
        }
        a.push_back(width);
        compare(a, 6291461);
    }
    std::mt19937_64 random(0xADE3602D);
    constexpr std::array<I, 9> kEdges{kLow, kLow + 1, kLow / 2, -1, 0, 1, kHigh / 2, kHigh - 1, kHigh};
    for (int trial = 0; trial < 4000; ++trial)
    {
        a.resize(random() % 32);
        const auto sample = [&]
        {
            return random() % 3 ? kEdges[random() % kEdges.size()] : static_cast<I>(random());
        };
        for (auto &x : a)
        {
            x = sample();
        }
        compare(a, sample());
        compare(a, 0);
    }
    check_table();
    check_dense();
}
