// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_OFFLINE_DISTINCT_COUNT_TEST_SOURCE
#define SIRKIT_OFFLINE_DISTINCT_COUNT_TEST_SOURCE "../../../Algorithm/Offline_Distinct_Count.cpp"
#endif
#include SIRKIT_OFFLINE_DISTINCT_COUNT_TEST_SOURCE
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <vector>

namespace
{
using Query = sirkit::DistinctCountQuery;

std::vector<std::size_t> Direct(std::span<const std::int64_t> values, std::span<const Query> queries)
{
    std::vector<std::size_t> answer;
    for (const auto &[left, right] : queries)
    {
        auto slice = values.subspan(left, right - left);
        answer.push_back(std::set<std::int64_t>(slice.begin(), slice.end()).size());
    }
    return answer;
}

#ifndef SKIP_RUNTIME_CHECKS
bool Rejects(std::span<const std::int64_t> values, Query query)
{
    try
    {
        sirkit::offline_distinct_count(values, std::array{query});
    }
    catch (const std::out_of_range &)
    {
        return true;
    }
    return false;
}
#endif
} // namespace

int main()
{
    assert(sirkit::offline_distinct_count({}, {}).empty());
    assert((sirkit::offline_distinct_count({}, std::array{Query{0, 0}, Query{0, 0}}) ==
            std::vector<std::size_t>{0, 0}));

    const std::array distinct_extremes{
        std::numeric_limits<std::int64_t>::min(),
        std::int64_t{0},
        std::numeric_limits<std::int64_t>::max()};
    if constexpr (std::numeric_limits<std::size_t>::digits > 32)
    {
        const volatile std::size_t large_count = static_cast<std::size_t>(std::uint64_t{1} << 32);
        assert(!sirkit::detail::CanPackDistinctPositions(0, large_count));
    }
    for (const std::size_t length : {13, 1023, 1024, 4099})
    {
        constexpr auto low = std::numeric_limits<std::int64_t>::min();
        std::vector<std::int64_t> wide(length);
        for (std::size_t i = 0; i < length; ++i)
        {
            const auto rank = static_cast<std::int64_t>(i * 101 % 43);
            wide[i] = low + 102'000'000 * rank;
        }
        const std::array queries{Query{0, length}, Query{3, length}, Query{3, 12}, Query{12, 12}, Query{9, length}};
        assert(sirkit::offline_distinct_count(wide, queries) == Direct(wide, queries));
    }
    // 1語の最新位置、複数語の印、右端が対象範囲を超える空区間。
    for (std::size_t n : {63, 64, 65, 127, 128, 129})
    {
        std::vector<std::int64_t> values(n + 1);
        std::vector<Query> ranges{{n + 1, n + 1}};
        for (std::size_t i = 0; i < n; ++i)
        {
            values[i] = static_cast<std::int64_t>(i % 7);
            ranges.push_back({i, n});
            ranges.push_back({i, i + 1});
        }
        assert(sirkit::offline_distinct_count(values, ranges) == Direct(values, ranges));
    }

    // 同じスロットを起点とする値を並べ、最後の1要素で整列へ切り替える。
    constexpr std::array<std::int64_t, 6> keys{0, 4181, 8362, 10946, 15127, 21892};
    std::vector<std::int64_t> collisions(8192);
    for (std::size_t i = 0; i < collisions.size(); ++i) collisions[i] = keys[i % 5];
    const std::array ranges{Query{0, 8192}, Query{4095, 8192}, Query{8187, 8192}, Query{1, 64}};
    assert(sirkit::offline_distinct_count(collisions, ranges) == Direct(collisions, ranges));
    collisions.back() = keys.back();
    assert(sirkit::offline_distinct_count(collisions, ranges) == Direct(collisions, ranges));

    // 1語に左端と次の照会番号を詰められない場合も、番号を切り詰めない。
    constexpr auto limit = std::numeric_limits<std::size_t>::max();
    const sirkit::detail::DistinctQueryLinks links(129, limit);
    assert(!links.packed);
    const auto [left, next] = links.decode(links.encode(limit - 1, limit), {limit - 1, limit});
    assert(left == limit - 1 && next == limit);
    if constexpr (std::numeric_limits<std::size_t>::digits >= 64)
    {
        const sirkit::detail::DistinctQueryLinks packed(UINT32_MAX, UINT32_MAX);
        assert(packed.packed);
        const auto [l, id] = packed.decode(packed.encode(UINT32_MAX - 1, UINT32_MAX), {0, 0});
        assert(l == UINT32_MAX - 1 && id == UINT32_MAX);
    }

    std::mt19937 random(275063);
    for (std::size_t n = 1, combinations = 3; n <= 7; ++n, combinations *= 3)
    {
        std::vector<Query> queries;
        for (std::size_t right = 0; right <= n; ++right)
        {
            for (std::size_t left = 0; left <= right; ++left)
            {
                queries.push_back({left, right});
            }
        }
        std::shuffle(queries.begin(), queries.end(), random);

        for (std::size_t p = 0; p < combinations; ++p)
        {
            std::vector<std::int64_t> values(n);
            auto digits = p;
            for (auto &value : values)
            {
                value = distinct_extremes[digits % distinct_extremes.size()];
                digits /= distinct_extremes.size();
            }
            assert(sirkit::offline_distinct_count(values, queries) == Direct(values, queries));
        }
    }

    // 多数の同じ右端を持ち、最後の出現だけが区間の内外を分ける。
    constexpr std::size_t kSize = 67'000;
    constexpr std::size_t kPeriod = 257;
    std::vector<std::int64_t> repeated(kSize);
    std::vector<Query> suffixes;
    for (std::size_t left = 0; left < kSize; ++left)
    {
        repeated[left] = static_cast<std::int64_t>(left % kPeriod);
        suffixes.push_back({left, kSize});
    }
    suffixes.push_back({kSize, kSize});
    std::shuffle(suffixes.begin(), suffixes.end(), random);
    const auto counts = sirkit::offline_distinct_count(repeated, suffixes);
    for (std::size_t i = 0; i < counts.size(); ++i)
    {
        assert(counts[i] == std::min(kPeriod, kSize - suffixes[i].left));
    }

#ifndef SKIP_RUNTIME_CHECKS
    assert(Rejects(distinct_extremes, {2, 1}));
    assert(Rejects(distinct_extremes, {0, 4}));
    assert(Rejects(distinct_extremes, {4, 4}));
    assert(Rejects({}, {1, 1}));
#endif
}
