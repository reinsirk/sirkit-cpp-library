// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Rectangle_Sum.cpp
// 参考: https://ei1333.github.io/library/other/static-point-add-rectangle-sum.hpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rectangle_sum.md
//
// API一覧
// RectangleSumPoint{x,y,weight}: 重み付きの格子点。座標・重みは符号付き64ビット。同じ座標の点も個別に加算。
// RectangleSumQuery{left,bottom,right,top}: 半開長方形[left,right)×[bottom,top)。空なら和は0。
// rectangle_sum(points,queries): 各長方形内の和をクエリ順に返す。O((N+Q) log(N+Q+1))時間・O(N+Q)領域。
// 和は2^64を法とし、符号付き64ビットに対応させて返す。検査有効時、左右または上下が逆ならstd::invalid_argument。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RECTANGLE_SUM_DEFINED
#define SIRKIT_RECTANGLE_SUM_DEFINED

struct RectangleSumPoint
{
    std::int64_t x;
    std::int64_t y;
    std::int64_t weight;
};

struct RectangleSumQuery
{
    std::int64_t left;
    std::int64_t bottom;
    std::int64_t right;
    std::int64_t top;
};

namespace detail
{
inline std::size_t CheckedRectangleSumEventCount(std::size_t queries, std::size_t capacity)
{
    if (queries > capacity / 2)
    {
        throw std::length_error("rectangle_sum: query count");
    }
    return 2 * queries;
}

template <class Record, class Key>
void SortRectangleCoordinates(std::vector<Record> &records, Key key)
{
    if (records.size() < 4096)
    {
        std::ranges::sort(records, {}, key);
        return;
    }
    if (std::ranges::is_sorted(records, {}, key))
    {
        return;
    }
    const auto bounds = std::ranges::minmax_element(records, {}, key);
    const auto origin = static_cast<std::uint64_t>(std::invoke(key, *bounds.min));
    const auto span = static_cast<std::uint64_t>(std::invoke(key, *bounds.max)) - origin;
    const auto width = std::bit_width(span);

    // 座標の最小値を原点とし、全要素で共通の上位桁を処理しない。
    constexpr unsigned digit_bits = 8;
    constexpr std::size_t buckets = std::size_t{1} << digit_bits;
    std::vector<Record> buffer(records.size());
    for (unsigned shift = 0; shift < width; shift += digit_bits)
    {
        const auto digit = [&](const Record &item)
        {
            return ((static_cast<std::uint64_t>(std::invoke(key, item)) - origin) >> shift) & (buckets - 1);
        };
        std::array<std::size_t, buckets> offsets{};
        for (const auto &item : records)
        {
            ++offsets[digit(item)];
        }
        std::size_t position = 0;
        for (auto &offset : offsets)
        {
            const auto count = offset;
            offset = position;
            position += count;
        }
        for (const auto &item : records)
        {
            buffer[offsets[digit(item)]++] = item;
        }
        records.swap(buffer);
    }
}

template <class Coordinate>
class RectangleRanks
{
public:
    explicit RectangleRanks(std::span<const Coordinate> sorted) : keys_(sorted)
    {
        constexpr unsigned digits = 12;
        if (keys_.size() < (std::size_t{1} << digits))
        {
            return;
        }
        const auto span = offset(keys_.back());
        const auto width = std::bit_width(span);
        shift_ = width > digits ? static_cast<unsigned>(width - digits) : 0;
        const auto last = static_cast<std::size_t>(span >> shift_);
        cuts_.resize(last + 2);
        std::size_t i = 0;
        for (std::size_t bucket = 0; bucket <= last; ++bucket)
        {
            const auto left = static_cast<std::uint64_t>(bucket) << shift_;
            // 最終バケットの左端も最大座標以下。
            while (offset(keys_[i]) < left)
            {
                ++i;
            }
            cuts_[bucket] = i;
        }
        cuts_.back() = keys_.size();
    }

    [[nodiscard]] std::size_t lower(std::int64_t bound) const
    {
        auto first = keys_.begin(), last = keys_.end();
        if (!cuts_.empty())
        {
            if (bound <= keys_.front())
            {
                return 0;
            }
            if (keys_.back() < bound)
            {
                return keys_.size();
            }
            const auto bucket = static_cast<std::size_t>(offset(bound) >> shift_);
            first += cuts_[bucket];
            last = keys_.begin() + cuts_[bucket + 1];
        }
        return static_cast<std::size_t>(std::lower_bound(first, last, bound) - keys_.begin());
    }

private:
    [[nodiscard]] std::uint64_t offset(std::int64_t key) const noexcept
    {
        return static_cast<std::uint64_t>(key) - static_cast<std::uint64_t>(keys_.front());
    }

    std::span<const Coordinate> keys_;
    std::vector<std::size_t> cuts_;
    unsigned shift_ = 0;
};

// 各段で8区間をまとめ、ブロック内の先頭からの和を保持する。
class RectangleSweepSums
{
    static constexpr std::size_t kRadix = 8;
    using Block = std::array<std::uint64_t, kRadix>;
    std::array<std::size_t, std::numeric_limits<std::size_t>::digits / 3 + 1> starts_{};
    std::size_t height_ = 0;
    std::vector<Block> tree_;

public:
    explicit RectangleSweepSums(std::size_t length)
    {
        std::size_t blocks = 0;
        for (; length != 0; length /= kRadix)
        {
            starts_[height_++] = blocks;
            blocks += length / kRadix + 1;
        }
        tree_.resize(blocks);
    }

    void add(std::size_t position, std::uint64_t weight) noexcept
    {
        for (std::size_t level = 0; level < height_; ++level)
        {
            auto &block = tree_[starts_[level] + position / kRadix];
            const auto index = position % kRadix;
            for (std::size_t i = 0; i < kRadix; ++i)
            {
                block[i] += index < i ? weight : 0;
            }
            position /= kRadix;
        }
    }

    [[nodiscard]] std::uint64_t sum(std::size_t left, std::size_t right) const noexcept
    {
        std::uint64_t weight = 0;
        for (std::size_t level = 0; level < height_ && left != right; ++level)
        {
            const auto start = starts_[level];
            weight += tree_[start + right / kRadix][right % kRadix] -
                      tree_[start + left / kRadix][left % kRadix];
            left /= kRadix;
            right /= kRadix;
        }
        return weight;
    }
};

template <class Coordinate, class Index>
std::vector<std::int64_t> SumRectangles(std::span<const RectangleSumPoint> points,
                                       std::span<const RectangleSumQuery> queries)
{
    struct CompactPoint
    {
        Coordinate x, y;
        std::int64_t weight;
    };
    using StoredPoint = std::conditional_t<std::same_as<Coordinate, std::int64_t>, RectangleSumPoint, CompactPoint>;
    auto ordered = [&]
    {
        if constexpr (std::same_as<StoredPoint, RectangleSumPoint>)
        {
            return std::vector(points.begin(), points.end());
        }
        else
        {
            std::vector<StoredPoint> result;
            result.reserve(points.size());
            for (const auto &[x, y, weight] : points)
            {
                result.push_back({static_cast<Coordinate>(x), static_cast<Coordinate>(y), weight});
            }
            return result;
        }
    }();
    SortRectangleCoordinates(ordered, &StoredPoint::y);
    std::vector<Coordinate> ys;
    ys.reserve(ordered.size());
    for (auto &point : ordered)
    {
        if (ys.empty() || ys.back() != point.y)
        {
            ys.push_back(point.y);
        }
        // 元のyはysに保持し、走査時に使う添字をコピー側へ格納する。
        point.y = static_cast<Coordinate>(ys.size() - 1);
    }
    const RectangleRanks<Coordinate> ranks(ys);

    struct Event
    {
        Coordinate x;
        Index begin;
        Index end;
        Index id_and_side;
    };
    std::vector<Event> events;
    events.reserve(CheckedRectangleSumEventCount(queries.size(), events.max_size()));
    for (std::size_t i = 0; i < queries.size(); ++i)
    {
        const auto &[left, bottom, right, top] = queries[i];
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || bottom > top)
        {
            throw std::invalid_argument("rectangle_sum: reversed rectangle");
        }
#endif
        if (left == right || bottom == top)
        {
            continue;
        }
        const auto begin = ranks.lower(bottom);
        const auto end = ranks.lower(top);
        if (begin == end)
        {
            continue;
        }
        events.push_back({static_cast<Coordinate>(left), static_cast<Index>(begin), static_cast<Index>(end),
                          static_cast<Index>(2 * i)});
        events.push_back({static_cast<Coordinate>(right), static_cast<Index>(begin), static_cast<Index>(end),
                          static_cast<Index>(2 * i + 1)});
    }

    std::vector<std::int64_t> answer(queries.size());
    if (events.empty())
    {
        return answer;
    }
    SortRectangleCoordinates(ordered, &StoredPoint::x);
    SortRectangleCoordinates(events, &Event::x);

    // 符号なしの加減算で途中の和を2^64を法として扱う。
    RectangleSweepSums sums(ys.size());
    std::size_t next = 0;
    for (const auto &[x, begin, end, id_and_side] : events)
    {
        // 境界と同じxの点はこの時点ではまだ加算しない。
        while (next < ordered.size() && ordered[next].x < x)
        {
            const auto &[px, rank, weight] = ordered[next++];
            sums.add(static_cast<std::size_t>(rank), static_cast<std::uint64_t>(weight));
        }
        const auto sum = sums.sum(begin, end);
        auto &value = answer[id_and_side / 2];
        const auto unsigned_value = std::bit_cast<std::uint64_t>(value);
        value = std::bit_cast<std::int64_t>(id_and_side % 2 == 0 ? unsigned_value - sum : unsigned_value + sum);
    }
    return answer;
}

inline bool CanCompactRectangleCounts(std::size_t points, std::size_t queries) noexcept
{
    constexpr auto limit = static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max());
    return points >= 4096 && points <= limit && queries <= limit;
}
} // namespace detail

inline std::vector<std::int64_t> rectangle_sum(std::span<const RectangleSumPoint> points,
                                               std::span<const RectangleSumQuery> queries)
{
    if (queries.empty())
    {
        return {};
    }
    constexpr auto kMinimum = std::numeric_limits<std::int32_t>::min();
    constexpr auto kMaximum = std::numeric_limits<std::int32_t>::max();
    const auto fits = [](std::int64_t x) { return kMinimum <= x && x <= kMaximum; };
    // 座標と番号が収まる場合は、整列中に運ぶ点とイベントを小さくする。
    if (detail::CanCompactRectangleCounts(points.size(), queries.size()) &&
        std::ranges::all_of(points, [&](const auto &point) { return fits(point.x) && fits(point.y); }) &&
        std::ranges::all_of(queries, [&](const auto &query)
                            { return fits(query.left) && fits(query.right) && fits(query.bottom) && fits(query.top); }))
    {
        return detail::SumRectangles<std::int32_t, std::uint32_t>(points,queries);
    }
    return detail::SumRectangles<std::int64_t, std::size_t>(points,queries);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
