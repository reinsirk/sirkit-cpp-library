// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Offline_Distinct_Count.cpp
// 参考（最終出現位置とFenwick Tree）: https://img.atcoder.jp/abc174/editorial.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/offline_distinct_count.md
//
// API一覧
// DistinctCountQuery{left,right}: 0始まりの半開区間[left,right)。0<=left<=right<=N。
// offline_distinct_count(values,queries): 区間内の値の種類数をクエリ順に返す。値は符号付き64ビット全域。
// 空区間は0。O((N+Q) log(N+2))時間・O(N+Q)領域。検査有効時、無効な区間はstd::out_of_range。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_OFFLINE_DISTINCT_COUNT_DEFINED
#define SIRKIT_OFFLINE_DISTINCT_COUNT_DEFINED

struct DistinctCountQuery
{
    std::size_t left;
    std::size_t right;
};

namespace detail
{
inline bool CanPackDistinctPositions(std::uint64_t span, std::size_t size) noexcept
{
    return span <= std::numeric_limits<std::uint32_t>::max() && size <= std::numeric_limits<std::uint32_t>::max();
}

inline void SortDistinctPositions(std::vector<std::uint64_t> &ordered, std::uint64_t span)
{
    if (ordered.size() < 1024)
    {
        std::sort(ordered.begin(), ordered.end());
        return;
    }
    constexpr unsigned kBits = 10;
    constexpr unsigned kBuckets = 1U << kBits;
    constexpr unsigned kMask = kBuckets - 1;
    const auto bits = std::bit_width(span);
    std::vector<std::uint64_t> buffer(ordered.size());
    // 入力は添字順なので、安定な基数ソートでは値を表す上位32ビットだけを使えばよい。
    for (unsigned shift = 32; shift < 32 + bits; shift += kBits)
    {
        std::array<std::uint32_t, kBuckets> positions{};
        for (const auto entry : ordered)
        {
            ++positions[(entry >> shift) & kMask];
        }
        std::uint32_t offset = 0;
        for (auto &position : positions)
        {
            offset += std::exchange(position, offset);
        }
        for (const auto entry : ordered)
        {
            buffer[positions[(entry >> shift) & kMask]++] = entry;
        }
        ordered.swap(buffer);
    }
}

inline std::vector<std::size_t> DistinctPreviousPositions(std::span<const std::int64_t> values)
{
    const auto n = values.size();
    std::vector<std::size_t> previous(n, n);
    auto minimum = values.front(), maximum = minimum;
    for (auto x : values)
    {
        minimum = std::min(minimum, x);
        maximum = std::max(maximum, x);
    }
    // 符号なしの差で、INT64_MINからINT64_MAXまでの幅も表せる。
    const auto key = [low = static_cast<std::uint64_t>(minimum)](std::int64_t value)
    {
        return static_cast<std::uint64_t>(value) - low;
    };
    const auto span = key(maximum);
    if (span < n)
    {
        std::vector<std::size_t> last(static_cast<std::size_t>(span) + 1, n);
        for (std::size_t i = 0; i < n; ++i)
        {
            previous[i] = std::exchange(last[static_cast<std::size_t>(key(values[i]))], i);
        }
        return previous;
    }
    // 値域が広くても種類が少なければ、小さな表で直前の位置が求まる。
    // 探索は各値5回まで。衝突が集中したら、列全体を従来通り整列する。
    constexpr unsigned kSlotBits = 12;
    constexpr std::size_t kSlots = 1U << kSlotBits;
    if (n >= kSlots)
    {
        std::vector<std::size_t> slots(kSlots, n);
        std::size_t i = 0;
        for (; i < n; ++i)
        {
            const auto hash = key(values[i]) * std::uint64_t{0x9e3779b97f4a7c15ULL};
            auto slot = static_cast<std::size_t>(hash >> (64 - kSlotBits));
            int probes = 0;
            while (slots[slot] != n && values[slots[slot]] != values[i])
            {
                if (++probes == 5) break;
                slot = (slot + 1) % kSlots;
            }
            if (probes == 5) break;
            previous[i] = std::exchange(slots[slot], i);
        }
        if (i == n) return previous;
        // 途中まで書いた値は正しい。初出位置の n も変わっていない。
    }
    if (CanPackDistinctPositions(span, n))
    {
        std::vector<std::uint64_t> ordered(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            ordered[i] = (key(values[i]) << 32) | i;
        }
        SortDistinctPositions(ordered, span);
        for (std::size_t i = 1; i < n; ++i)
        {
            if ((ordered[i - 1] >> 32) == (ordered[i] >> 32))
            {
                previous[static_cast<std::uint32_t>(ordered[i])] = static_cast<std::uint32_t>(ordered[i - 1]);
            }
        }
        return previous;
    }

    // 値の幅または添字が32ビットに収まらなければ、元の型のまま整列する。
    std::vector<std::pair<std::int64_t, std::size_t>> ordered(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        ordered[i] = {values[i], i};
    }
    std::sort(ordered.begin(), ordered.end());
    for (std::size_t i = 1; i < n; ++i)
    {
        if (ordered[i - 1].first == ordered[i].first)
        {
            previous[ordered[i].second] = ordered[i - 1].second;
        }
    }
    return previous;
}

// 右端ごとの連結リストを未回答の answer[id] に置く。
// 1語に収まる場合は左端も同居させ、照会時のランダムアクセスを減らす。
struct DistinctQueryLinks
{
    const bool packed;

    DistinctQueryLinks(std::size_t length, std::size_t count)
        : packed(std::numeric_limits<std::size_t>::digits >= 64 && CanPackDistinctPositions(length, count))
    {
    }

    std::size_t encode(std::size_t left, std::size_t next) const
    {
        return packed ? static_cast<std::size_t>((std::uint64_t{left} << 32) | next) : next;
    }

    std::pair<std::size_t, std::size_t> decode(std::size_t link, const DistinctCountQuery &query) const
    {
        if (packed) return {std::uint64_t{link} >> 32, static_cast<std::uint32_t>(link)};
        return {query.left, link};
    }
};
} // namespace detail

inline std::vector<std::size_t> offline_distinct_count(std::span<const std::int64_t> values,
                                                       std::span<const DistinctCountQuery> queries)
{
    std::size_t n = 0;
    for (const auto &[left, right] : queries)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > values.size())
        {
            throw std::out_of_range("offline_distinct_count: query range");
        }
#endif
        if (left != right)
        {
            n = std::max(n, right);
        }
    }
    const auto no_query = queries.size();
    std::vector<std::size_t> answer(no_query);
    if (n == 0)
    {
        return answer;
    }

    const auto previous = detail::DistinctPreviousPositions(values.first(n));
    // 各右端での最新位置が1語に収まるなら、区間ごとに直接数える。
    if (n <= 64)
    {
        std::array<std::uint64_t, 65> latest;
        latest[0] = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            latest[i + 1] = latest[i] | (std::uint64_t{1} << i);
            if (previous[i] != n) latest[i + 1] &= ~(std::uint64_t{1} << previous[i]);
        }
        for (std::size_t id = 0; id < no_query; ++id)
        {
            const auto [l, r] = queries[id];
            if (l != r) answer[id] = std::popcount(latest[r] >> l);
        }
        return answer;
    }
    const detail::DistinctQueryLinks links(n, no_query);
    std::vector<std::size_t> head(n, no_query);
    for (std::size_t id = 0; id < no_query; ++id)
    {
        const auto &[left, right] = queries[id];
        if (left != right)
        {
            const auto next = std::exchange(head[right - 1], id);
            answer[id] = links.encode(left, next);
        }
    }

    // 各位置は一度だけ最新でなくなる。64位置を1語にまとめ、
    // Fenwick木には語ごとの印の個数を入れる。
    const auto words = (n - 1) / 64 + 1;
    std::vector<std::uint64_t> marks(words);
    std::vector<std::size_t> tree(words);
    std::size_t total = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto old = previous[i];
        if (old == n)
        {
            ++total;
        }
        else
        {
            marks[old / 64] |= std::uint64_t{1} << (old % 64);
            for (auto word = old / 64; word < words; word |= word + 1)
            {
                ++tree[word];
            }
        }
        for (auto id = head[i]; id != no_query;)
        {
            const auto [left, next] = links.decode(answer[id], queries[id]);
            const auto mask = (std::uint64_t{1} << (left % 64)) - 1;
            std::size_t outside = std::popcount(marks[left / 64] & mask);
            for (auto word = left / 64; word != 0; word &= word - 1)
            {
                outside += tree[word - 1];
            }
            answer[id] = total + outside - left;
            id = next;
        }
    }
    return answer;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
