// SPDX-License-Identifier: CC0-1.0
#include "../../../DataStructure/Static_Range_Mode.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
template <class T>
void CheckAllRanges(const std::vector<T> &values)
{
    const sirkit::StaticRangeMode<T> mode(values);
    const auto n = static_cast<int>(values.size());
    assert(mode.size() == n);
    for (int l = 0; l <= n; ++l)
    {
        assert(!mode.query(l, l));
        std::map<T, int> counts;
        int best = 0;
        for (int r = l + 1; r <= n; ++r)
        {
            best = std::max(best, ++counts[values[r - 1]]);
            const auto result = mode.query(l, r);
            assert(result && result->second == best && counts[result->first] == best);
        }
    }
}
}

int main()
{
    using sirkit::StaticRangeMode;
    CheckAllRanges(std::vector<int>{});
    CheckAllRanges(std::vector<int>{7});
    CheckAllRanges(std::vector<std::int64_t>{
        std::numeric_limits<std::int64_t>::min(),
        5,
        std::numeric_limits<std::int64_t>::max(),
        5,
        -1,
        -1,
    });
    CheckAllRanges(std::vector<std::string>{"charlie", "alfa", "bravo", "bravo", "alfa"});
    CheckAllRanges(std::vector<int>(100, 42));
    std::vector<int> distinct(100);
    std::iota(distinct.begin(), distinct.end(), -50);
    CheckAllRanges(distinct);

    // 中央だけの勝者が左右の端の追加で逆転する。
    std::vector<int> fringe(100);
    std::iota(fringe.begin(), fringe.end(), 1000);
    std::fill(fringe.begin() + 11, fringe.begin() + 21, 1);
    std::fill(fringe.begin() + 22, fringe.begin() + 31, 2);
    fringe[10] = fringe[88] = fringe[89] = 2;
    const StaticRangeMode<int> fringe_mode(fringe);
    assert((fringe_mode.query(11, 88) == std::pair{1, 10}));
    assert((fringe_mode.query(10, 89) == std::pair{2, 11}));
    assert((fringe_mode.query(11, 90) == std::pair{2, 11}));
    const auto tied = fringe_mode.query(10, 88);
    assert(tied && (tied->first == 1 || tied->first == 2) && tied->second == 10);
    CheckAllRanges(fringe);
    // 完全ブロックだけで全体の最頻数に達する場合と、端で初めて達する場合。
    std::vector<int> grouped(144);
    for (int i = 0; i < 144; ++i)
    {
        grouped[i] = i / 6;
    }
    CheckAllRanges(grouped);
    grouped.back() = grouped.front();
    CheckAllRanges(grouped);

    // 幅8、頻度の上限17。右端の端数で上限に達し、中央では別の値が勝つ。
    std::vector<int> capped(256);
    std::iota(capped.begin(), capped.end(), 100);
    std::fill_n(capped.begin(), 16, 1);
    std::fill_n(capped.begin() + 16, 15, 2);
    capped[32] = capped[33] = capped[34] = 2;
    CheckAllRanges(capped);
    // 同じブロック内の重複と、離れたブロックでの再出現。
    for (int i = 0; i < 256; ++i)
    {
        capped[i] = (i / 7) % 12;
    }
    CheckAllRanges(capped);
    std::reverse(capped.begin(), capped.end());
    CheckAllRanges(capped);

    // 32個の境界と短区間の切り替えをまたぐ全区間。同率、末尾の端数も含む。
    std::vector<int> dense(519);
    for (int i = 0; i < 519; ++i)
    {
        dense[i] = (i * 7) % 13 - 6;
    }
    CheckAllRanges(dense);
    std::fill_n(dense.begin(), 258, -6);
    CheckAllRanges(dense);

    // 同じハッシュ位置を共有する整数。符号の異なる値を含めて再圧縮する。
    std::vector<int> collisions{-1, 0, -1};
    for (int i = 1; collisions.size() < 24; ++i)
    {
        if ((static_cast<std::uint32_t>(i) * 2654435769u) >> 21 == 0)
        {
            collisions.push_back(i);
        }
    }
    collisions.push_back(collisions[6]);
    CheckAllRanges(collisions);

    // 単調な3種類は、すべて頻出でも初到達表を作らずに処理する。
    std::vector<int> ordered(240);
    for (int i = 0; i < 240; ++i)
    {
        ordered[i] = i / 80;
    }
    CheckAllRanges(ordered);
    // 両端が単発で、中央には長さの異なる連続部分と最多の同点がある。
    std::vector<int> groups{0, 1, 2, 2, 3, 3, 3, 4, 5, 5, 6, 7, 8, 8, 9, 9, 9, 10, 11};
    CheckAllRanges(groups);
    std::reverse(groups.begin(), groups.end());
    CheckAllRanges(groups);
    // 16ビットの累積個数の上限と、その直後。どちらも同じ最頻値を返す。
    std::vector<int> limit;
    for (int i = 0; i < 65535; ++i)
    {
        limit.push_back(0);
        if (i % 4 == 0)
        {
            limit.push_back(1 + i / 4 % 2);
        }
    }
    for (int count : {65535, 65536})
    {
        const StaticRangeMode mode(limit);
        assert((mode.query(0, mode.size()) == std::pair{0, count}));
        assert((mode.query(1, mode.size() - 1) == std::pair{0, count - 2}));
        limit.push_back(0);
    }

    // 両端の端数を足してちょうど16ビット上限。最後の番号の後ろには表の余白がある。
    for (int kinds : {16, 17, 129})
    {
        std::vector<int> padded;
        for (int i = 0; i < 641; ++i)
        {
            padded.push_back(i % (kinds - 1));
        }
        padded.insert(padded.end(), 65535, -1);
        const StaticRangeMode padded_mode(padded);
        assert((padded_mode.query(641, padded_mode.size()) == std::pair{-1, 65535}));
        assert((padded_mode.query(642, padded_mode.size() - 1) == std::pair{-1, 65533}));
        assert((padded_mode.query(609, 674) == std::pair{-1, 33}));
        // 左端31個、右端17個と18個。外側に広げると別の値も含む。
        assert((padded_mode.query(641, 817) == std::pair{-1, 176}));
        assert((padded_mode.query(641, 818) == std::pair{-1, 177}));
        // 末尾がブロック境界でなければ、右側に広げられない。
        padded.pop_back();
        const StaticRangeMode tail(padded);
        assert((tail.query(641, tail.size()) == std::pair{-1, 65534}));
    }

    // 単発の値と複数の頻出値が混在する。得点の上位16ビットの上限をまたぐ。
    for (int count : {65535, 65536})
    {
        std::vector<int> sparse(1024);
        std::iota(sparse.begin(), sparse.end(), 0);
        sparse.insert(sparse.end(), 2048, -2);
        sparse.insert(sparse.end(), count, -1);
        const StaticRangeMode sparse_mode(sparse);
        assert((sparse_mode.query(3, sparse_mode.size() - 1) == std::pair{-1, count - 1}));
        assert((sparse_mode.query(3, 3300) == std::pair{-2, 2048}));
    }

    std::vector<int> many(513);
    std::iota(many.begin(), many.end(), -256);
    std::swap(many.front(), many.back());
    CheckAllRanges(many);
    std::mt19937 rng(7336798);
    for (int trial = 0; trial < 650; ++trial)
    {
        const int n = trial % 92;
        std::vector<int> values(n);
        for (auto &value : values)
        {
            value = static_cast<int>(rng() % (1 + trial % 71)) - 37;
        }
        CheckAllRanges(values);
    }

    sirkit::detail::CheckStaticRangeModeSize(std::numeric_limits<int>::max());
    try
    {
        sirkit::detail::CheckStaticRangeModeSize(static_cast<std::size_t>(std::numeric_limits<int>::max()) + 1);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }

#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &[left, right] : {std::pair{-1, 4}, std::pair{10, 9}, std::pair{0, 101}})
    {
        try
        {
            (void)fringe_mode.query(left, right);
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
#endif
}
