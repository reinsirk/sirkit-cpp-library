#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_MAXIMUM_WEIGHT_WINDOW_DEFINED
#define SIRKIT_MAXIMUM_WEIGHT_WINDOW_DEFINED

struct WeightedWindowPoint
{
    std::int32_t x, y;
    std::int64_t weight;
};

struct WeightedWindowMaximum
{
    std::int64_t weight, left, bottom;
};

namespace detail
{
inline void CheckWindowPointCount(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()) / 2)
    {
        throw std::length_error("maximum_weight_window: too many points");
    }
}

struct WindowGroup
{
    std::size_t first, last;
};

// 整列済みの座標から、点が入る位置と出る位置の2列を併合する。
// 同時に出入りする点をまとめて渡す。途中の状態は窓の配置に対応しない。
template <class Coordinate, class Visit>
void SweepWindowBoundaries(std::size_t n, std::uint32_t length, Coordinate coordinate, Visit visit)
{
    const auto next_group = [&](std::size_t i)
    {
        const auto value = coordinate(i);
        do
        {
            ++i;
        } while (i < n && coordinate(i) == value);
        return i;
    };
    std::size_t start = 0, finish = 0;
    while (finish < n)
    {
        const auto low = start < n ? static_cast<std::int64_t>(coordinate(start)) + 1 - length
                                   : std::numeric_limits<std::int64_t>::max();
        const auto high = static_cast<std::int64_t>(coordinate(finish)) + 1;
        const auto x = std::min(low, high);
        const WindowGroup entering{start, low == x ? next_group(start) : start};
        const WindowGroup leaving{finish, high == x ? next_group(finish) : finish};
        if (!visit(x, entering, leaving))
        {
            break;
        }
        start = entering.last;
        finish = leaving.last;
    }
}

class WindowMaximumTree
{
    using Weight = std::int64_t;
    unsigned base_;
    std::vector<Weight> differences_;
    Weight maximum_ = 0;

    // 子の最大値を L,R とすると保管するのは L-R だけ。
    // 更新前後とも R を基準にすれば、親の最大値の変化量も差から求まる。
    Weight change(unsigned node, Weight left, Weight right) noexcept
    {
        const Weight old = differences_[node];
        const Weight adjusted_left = old + left;
        differences_[node] = adjusted_left - right;
        return std::max(adjusted_left, right) - std::max<Weight>(old, 0);
    }

public:
    explicit WindowMaximumTree(unsigned n)
        : base_(std::bit_ceil(n)), differences_(base_)
    {
    }

    void add(unsigned first, unsigned last, Weight weight) noexcept
    {
        unsigned p = base_ + first, q = base_ + last - 1;
        Weight left = weight, right = weight;
        // 左端を含む部分木では右側、右端を含む部分木では左側が加算対象。
        // 兄弟全体を覆うときは、その中の差は変えずに最大値だけを動かす。
        while ((p >> 1) != (q >> 1))
        {
            left = change(p >> 1, (p & 1) ? 0 : left, (p & 1) ? left : weight);
            right = change(q >> 1, (q & 1) ? weight : right, (q & 1) ? right : 0);
            p >>= 1;
            q >>= 1;
        }
        Weight delta = weight;
        if (p != q)
        {
            p >>= 1;
            delta = change(p, left, right);
        }
        // 両端を含む頂点から上では片側だけが変化する。
        while (p > 1 && delta != 0)
        {
            delta = change(p >> 1, (p & 1) ? 0 : delta, (p & 1) ? delta : 0);
            p >>= 1;
        }
        maximum_ += delta;
    }

    [[nodiscard]] Weight maximum() const noexcept
    {
        return maximum_;
    }

    [[nodiscard]] unsigned rightmost() const noexcept
    {
        unsigned p = 1;
        while (p < base_)
        {
            p = 2 * p + static_cast<unsigned>(differences_[p] <= 0);
        }
        return p - base_;
    }
};

struct WindowInterval
{
    std::int32_t x;
    unsigned first, last;
    std::int64_t weight;
};

inline std::vector<std::int64_t> BuildWindowIntervals(std::span<const WeightedWindowPoint> points,
                                                      std::uint32_t height, std::vector<WindowInterval> &entries)
{
    const auto n = points.size();
    std::vector<std::int32_t> coordinate(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        coordinate[i] = points[i].x;
    }
    {
        const auto order = RadixSortOrder(coordinate);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto [x, y, w] = points[order[i]];
            coordinate[i] = y;
            entries[i] = {x, 0, 0, w};
        }
    }
    const auto order = RadixSortOrder(coordinate);
    std::vector<std::int64_t> positions;
    positions.reserve(n);
    std::int64_t previous = 0;
    const auto boundary = [&](std::int64_t value, WindowGroup entering, WindowGroup leaving)
    {
        // 正の最大値が最後に現れるのは、和が下がる境界の直前。
        // 負の点が入るか、正の点が出る可能性がある境界だけを使う。
        bool downward = false;
        for (auto i = entering.first; i < entering.last; ++i)
        {
            auto &entry = entries[order[i]];
            // y の安定ソート後も同じ y の中では x 順なので、重複点をここでまとめる。
            if (i > entering.first && entries[order[i - 1]].x == entry.x)
            {
                entry.weight += std::exchange(entries[order[i - 1]].weight, 0);
            }
            downward |= entry.weight < 0;
        }
        for (auto i = leaving.first; i < leaving.last; ++i)
        {
            downward |= entries[order[i]].weight > 0;
        }
        // 高さが正なので最初の境界は必ず点が入る位置。そこより前では和は0。
        if (downward && entering.first != 0)
        {
            positions.push_back(previous);
        }
        previous = value;
        const auto rank = static_cast<unsigned>(positions.size());
        for (auto i = entering.first; i < entering.last; ++i)
        {
            entries[order[i]].first = rank;
        }
        for (auto i = leaving.first; i < leaving.last; ++i)
        {
            entries[order[i]].last = rank;
        }
        return true;
    };
    SweepWindowBoundaries(n, height, [&](std::size_t i)
                          {
                              return coordinate[order[i]];
                          },
                          boundary);
    std::erase_if(entries, [](const auto &entry)
                  {
                      return entry.first == entry.last || entry.weight == 0;
                  });
    return positions;
}
}

[[nodiscard]] inline WeightedWindowMaximum maximum_weight_window(std::span<const WeightedWindowPoint> points,
                                                                 std::uint32_t width, std::uint32_t height)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (width == 0 || height == 0)
    {
        throw std::invalid_argument("maximum_weight_window: positive width and height required");
    }
#endif
    detail::CheckWindowPointCount(points.size());
    if (points.empty())
    {
        return {0, 0, 0};
    }
    std::uint64_t available = std::numeric_limits<std::int64_t>::max();
    std::int64_t upper = 0;
    bool negative = false, all_positive = true;
    auto min_x = points.front().x, max_x = min_x, min_y = points.front().y, max_y = min_y;
    for (const auto &[x, y, weight] : points)
    {
        const auto bits = static_cast<std::uint64_t>(weight);
        const auto magnitude = weight < 0 ? 0 - bits : bits;
        if (magnitude > available)
        {
            throw std::overflow_error("maximum_weight_window: total magnitude out of range");
        }
        available -= magnitude;
        upper += std::max<std::int64_t>(0, weight);
        negative |= weight < 0;
        all_positive &= weight > 0;
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
    }
    const auto past_last_x = static_cast<std::int64_t>(max_x) + 1;
    WeightedWindowMaximum best{0, past_last_x, 0};
    if (upper == 0)
    {
        return best;
    }
    const auto past_last_y = static_cast<std::int64_t>(max_y) + 1;
    if (all_positive && past_last_x - min_x <= width && past_last_y - min_y <= height)
    {
        return {upper, past_last_x - width, past_last_y - height};
    }

    std::vector<detail::WindowInterval> entries(points.size());
    const auto positions = detail::BuildWindowIntervals(points, height, entries);
    detail::WindowMaximumTree tree(static_cast<unsigned>(positions.size()));
    const auto boundary = [&](std::int64_t x, detail::WindowGroup entering, detail::WindowGroup leaving)
    {
        for (auto i = entering.first; i < entering.last; ++i)
        {
            const auto &entry = entries[i];
            tree.add(entry.first, entry.last, entry.weight);
        }
        for (auto i = leaving.first; i < leaving.last; ++i)
        {
            const auto &entry = entries[i];
            tree.add(entry.first, entry.last, -entry.weight);
        }
        if (tree.maximum() > best.weight)
        {
            best = {tree.maximum(), x, positions[tree.rightmost()]};
        }
        return best.weight < upper && (negative || entering.last < entries.size());
    };
    detail::SweepWindowBoundaries(entries.size(), width, [&](std::size_t i)
                                  {
                                      return entries[i].x;
                                  },
                                  boundary);
    return best;
}

#endif
