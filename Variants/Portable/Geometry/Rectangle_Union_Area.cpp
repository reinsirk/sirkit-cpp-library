// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Rectangle_Union_Area.cpp
// 参考（包含の事前判定）: https://judge.yosupo.jp/submission/419474
// 参考（端点の順位付けと被覆長の更新）: https://judge.yosupo.jp/submission/403009
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/rectangle_union_area.md
//
// API一覧
// AreaRectangle{left,bottom,right,top}: 整数座標で軸に平行な長方形。
// rectangle_union_area(rectangles): 和集合の面積をuint64_tで返す。面積が型を超えるとoverflow_error。
// rectangle_union_perimeter(rectangles): 穴の境界も含む和集合の周長をuint64_tで返す。型を超えるとoverflow_error。
// 幅または高さ0は無視する。座標の上下左右は整列済みとする。O(n log(n+1))時間・O(n)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) \
    && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define SIRKIT_RECTANGLE_COVERAGE_AVX2
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RECTANGLE_UNION_AREA_DEFINED
#define SIRKIT_RECTANGLE_UNION_AREA_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline std::size_t rectangle_area_workspace(std::size_t count, std::size_t scale, std::size_t limit)
{
    if (count > limit / scale)
    {
        throw std::length_error("rectangle_union_area: workspace too large");
    }
    return count * scale;
}
} // namespace detail

struct AreaRectangle
{
    std::int64_t left, bottom, right, top;
};

namespace detail
{
inline bool rectangle_contains(const AreaRectangle &outer, const AreaRectangle &inner)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (inner.left > inner.right || inner.bottom > inner.top)
    {
        return false;
    }
#endif
    return outer.left <= inner.left && inner.right <= outer.right
        && outer.bottom <= inner.bottom && inner.top <= outer.top;
}

inline std::vector<AreaRectangle> prune_contained_rectangles(std::span<const AreaRectangle> rectangles)
{
    constexpr std::size_t sample_count = 128;
    constexpr std::size_t min_remaining = 2048;
    constexpr std::size_t max_passes = 24;
    // 標本は省略処理を始めるかどうかだけに使う。
    std::array<AreaRectangle, max_passes> retained;
    std::vector<AreaRectangle> remaining;
    std::size_t passes = 0;
    while (passes < max_passes && rectangles.size() >= min_remaining)
    {
        const auto stride = rectangles.size() / sample_count;
        AreaRectangle pivot{};
        long double largest = 0;
        const auto consider = [&](const AreaRectangle &rect)
        {
            if (rect.left >= rect.right || rect.bottom >= rect.top)
            {
                return;
            }
            const auto width = static_cast<std::uint64_t>(rect.right) - static_cast<std::uint64_t>(rect.left);
            const auto height = static_cast<std::uint64_t>(rect.top) - static_cast<std::uint64_t>(rect.bottom);
            const auto area = static_cast<long double>(width) * height;
            if (largest < area)
            {
                largest = area;
                pivot = rect;
            }
        };
        if (passes == 0)
        {
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                consider(rectangles[i * stride]);
            }
        }
        if (passes == 0 && largest == 0)
        {
            break;
        }
        const auto contained = [&](const AreaRectangle &rect) { return rectangle_contains(pivot, rect); };
        if (passes == 0)
        {
            std::size_t hits = 0;
            for (std::size_t i = 0; i < sample_count; ++i)
            {
                hits += contained(rectangles[i * stride]);
            }
            if (hits < sample_count / 8)
            {
                break;
            }
        }
        for (const auto &rect : rectangles)
        {
            consider(rect);
        }
        const auto before = rectangles.size();
        retained[passes++] = pivot;
        if (passes == 1)
        {
            remaining.reserve(before);
            for (const auto &rect : rectangles)
            {
                if (!contained(rect))
                {
                    remaining.push_back(rect);
                }
            }
        }
        else
        {
            remaining.erase(std::remove_if(remaining.begin(), remaining.end(), contained), remaining.end());
        }
        if (before - remaining.size() < before / 32)
        {
            break;
        }
        rectangles = remaining;
    }
    remaining.insert(remaining.end(), retained.begin(), retained.begin() + passes);
    return remaining;
}

template <class Item, class Coordinate>
void sort_rectangle_coordinates(std::vector<Item> &items, Coordinate Item::*coordinate)
{
    if (items.size() < 2048)
    {
        std::ranges::sort(items, {}, coordinate);
        return;
    }

    using Unsigned = std::make_unsigned_t<Coordinate>;
    constexpr Unsigned sign = Unsigned{1} << (std::numeric_limits<Unsigned>::digits - 1);
    const auto first = static_cast<Unsigned>(items.front().*coordinate);
    Unsigned variation = 0;
    auto previous = items.front().*coordinate;
    bool ordered = true;
    for (const auto &item : items)
    {
        const auto value = item.*coordinate;
        ordered &= previous <= value;
        variation |= static_cast<Unsigned>(value) ^ first;
        previous = value;
    }
    if (ordered)
    {
        return;
    }

    std::vector<Item> buffer(items.size());
    for (unsigned shift = 0; shift < std::bit_width(variation); shift += 8)
    {
        if (((variation >> shift) & 255) == 0)
        {
            continue;
        }
        const auto bucket = [&](const Item &item)
        {
            return ((static_cast<Unsigned>(item.*coordinate) ^ sign) >> shift) & 255;
        };
        std::array<std::size_t, 256> offsets{};
        for (const auto &item : items)
        {
            ++offsets[bucket(item)];
        }
        std::size_t offset = 0;
        for (auto &count : offsets)
        {
            const auto size = count;
            count = offset;
            offset += size;
        }
        for (const auto &item : items)
        {
            buffer[offsets[bucket(item)]++] = item;
        }
        items.swap(buffer);
    }
}

inline bool rectangle_sweep_uses_narrow_nodes(std::uint64_t height, std::size_t events)
{
    return height <= std::numeric_limits<std::uint32_t>::max()
        && events <= std::numeric_limits<std::uint32_t>::max();
}

inline bool rectangle_sweep_uses_compact_events(std::size_t count)
{
    return count >= 8192 && count <= std::numeric_limits<std::uint32_t>::max() / 2;
}

inline bool rectangle_fits_compact_event(const AreaRectangle &rect)
{
    constexpr auto lo = std::numeric_limits<std::int32_t>::min();
    constexpr auto hi = std::numeric_limits<std::int32_t>::max();
    return lo <= rect.left && rect.right <= hi && lo <= rect.bottom && rect.top <= hi
        && rect.left <= rect.right && rect.bottom <= rect.top;
}

inline bool rectangle_sweep_supports_avx2() noexcept
{
#ifdef SIRKIT_RECTANGLE_COVERAGE_AVX2
    return __builtin_cpu_supports("avx2");
#else
    return false;
#endif
}

#ifdef SIRKIT_RECTANGLE_COVERAGE_AVX2
class RectangleCoverageTree32
{
    static constexpr unsigned bits = 3;
    static constexpr unsigned fanout = 1u << bits;
    static constexpr unsigned mask = fanout - 1;

    struct alignas(64) Group
    {
        std::array<std::uint32_t, fanout> cover{};
        // この段のcoverを反映する前に、下の段に残っている未被覆長。
        std::array<std::uint32_t, fanout> gap{};
    };

    std::vector<Group> groups_;
    std::array<std::size_t, std::numeric_limits<std::size_t>::digits> offsets_{};
    std::size_t height_ = 0;
    std::uint32_t width_, uncovered_;

    static std::uint32_t child_changed(Group &group, unsigned lane, std::uint32_t change)
    {
        if (change == 0)
        {
            return 0;
        }
        group.gap[lane] += change;
        return group.cover[lane] == 0 ? change : 0;
    }

    [[gnu::target("avx2")]] static std::uint32_t cover_changed(Group &group, unsigned lanes, bool enter)
    {
        if (lanes == 0)
        {
            return 0;
        }
        const auto bits = _mm256_setr_epi32(1, 2, 4, 8, 16, 32, 64, 128);
        const auto use = _mm256_cmpgt_epi32(_mm256_and_si256(bits, _mm256_set1_epi32(lanes)), _mm256_setzero_si256());
        const auto old = _mm256_load_si256(reinterpret_cast<const __m256i *>(group.cover.data()));
        const auto equally_covered = _mm256_cmpeq_epi32(old, _mm256_set1_epi32(enter ? 0 : 1));
        const auto nonempty = _mm256_and_si256(use, equally_covered);
        const auto gaps = _mm256_load_si256(reinterpret_cast<const __m256i *>(group.gap.data()));
        const auto selected = _mm256_and_si256(gaps, nonempty);
        const auto step = _mm256_and_si256(use, _mm256_set1_epi32(enter ? 1 : -1));
        _mm256_store_si256(reinterpret_cast<__m256i *>(group.cover.data()), _mm256_add_epi32(old, step));
        const auto halves = _mm_add_epi32(_mm256_castsi256_si128(selected), _mm256_extracti128_si256(selected, 1));
        const auto pairs = _mm_add_epi32(halves, _mm_srli_si128(halves, 8));
        const auto sum = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_add_epi32(pairs, _mm_srli_si128(pairs, 4))));
        return enter ? 0u - sum : sum;
    }

public:
    template <class Coordinate>
    explicit RectangleCoverageTree32(const std::vector<Coordinate> &y)
        : width_(static_cast<std::uint32_t>(y.back()) - static_cast<std::uint32_t>(y.front())),
          uncovered_(width_)
    {
        auto cells = y.size() - 1;
        std::size_t total = 0;
        while (true)
        {
            offsets_[height_++] = total;
            cells = ((cells - 1) >> bits) + 1;
            total += rectangle_area_workspace(cells, 1, groups_.max_size() - total);
            if (cells == 1)
            {
                break;
            }
        }
        groups_.resize(total);
        for (std::size_t i = 0; i + 1 < y.size(); ++i)
        {
            groups_[i >> bits].gap[i & mask] = static_cast<std::uint32_t>(y[i + 1]) - static_cast<std::uint32_t>(y[i]);
        }
        for (std::size_t level = 1; level < height_; ++level)
        {
            const auto first = offsets_[level - 1];
            const auto next = offsets_[level];
            for (std::size_t i = first; i < next; ++i)
            {
                std::uint32_t sum = 0;
                for (const auto length : groups_[i].gap)
                {
                    sum += length;
                }
                const auto index = i - first;
                groups_[next + (index >> bits)].gap[index & mask] = sum;
            }
        }
    }

    [[nodiscard]] std::uint32_t length() const noexcept
    {
        return width_ - uncovered_;
    }

    [[gnu::target("avx2")]] void update(std::size_t left, std::size_t right, bool enter)
    {
        auto first = left, last = right - 1;
        std::uint32_t lo_change = 0, hi_change = 0;
        for (std::size_t level = 0; level < height_; ++level)
        {
            const auto lg = first >> bits, rg = last >> bits;
            const auto next_left = (left + mask) >> bits;
            const auto next_right = right >> bits;

            unsigned lo_lanes = 0, hi_lanes = 0;
            if (left < right)
            {
                const auto lo_tail = std::min(right, next_left << bits) - left;
                lo_lanes = ((1u << lo_tail) - 1) << (left & mask);
                if (next_left <= next_right)
                {
                    hi_lanes = (1u << (right & mask)) - 1;
                }
            }

            auto &lo = groups_[offsets_[level] + lg];
            lo_change = child_changed(lo, first & mask, lo_change);
            if (lg == rg)
            {
                lo_change += child_changed(lo, last & mask, hi_change);
                lo_change += cover_changed(lo, lo_lanes | hi_lanes, enter);
                hi_change = 0;
            }
            else
            {
                auto &hi = groups_[offsets_[level] + rg];
                hi_change = child_changed(hi, last & mask, hi_change);
                lo_change += cover_changed(lo, lo_lanes, enter);
                hi_change += cover_changed(hi, hi_lanes, enter);
            }

            left = next_left;
            right = next_right;
            if (left >= right && (lo_change | hi_change) == 0)
            {
                return;
            }
            first = lg;
            last = rg;
        }
        // 減少分も剰余で運ぶ。根で反映した結果は座標幅に収まる。
        uncovered_ += lo_change + hi_change;
    }
};

#endif

template <bool Boundary, bool Transpose = false, class Coordinate = std::int64_t, class Index = std::size_t>
std::uint64_t rectangle_union_sweep(std::span<const AreaRectangle> rectangles,
                     [[maybe_unused]] bool use_avx2 = rectangle_sweep_supports_avx2())
{
    struct Event
    {
        Coordinate x;
        Index begin, end;
        [[nodiscard]] bool enter() const noexcept
        {
            return begin < end;
        }
    };
    struct Endpoint
    {
        Coordinate y;
        Index index;
    };
    std::vector<Event> events;
    std::vector<Coordinate> y;
    {
        std::vector<Endpoint> endpoints;
        const auto capacity = detail::rectangle_area_workspace(rectangles.size(), 2,
            std::min({events.max_size(), y.max_size(), endpoints.max_size()}));
        events.reserve(capacity);
        endpoints.reserve(capacity);
        for (auto [left, bottom, right, top] : rectangles)
        {
            if constexpr (Transpose)
            {
                std::swap(left, bottom);
                std::swap(right, top);
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (left > right || bottom > top)
            {
                throw std::invalid_argument("rectangle_union_area: reversed interval");
            }
#endif
            if (left == right || bottom == top)
            {
                continue;
            }
            const auto index = events.size();
            events.push_back({static_cast<Coordinate>(left), 0, 0});
            events.push_back({static_cast<Coordinate>(right), 0, 0});
            endpoints.push_back({static_cast<Coordinate>(bottom), static_cast<Index>(index)});
            endpoints.push_back({static_cast<Coordinate>(top), static_cast<Index>(index + 1)});
        }
        if (events.empty())
        {
            return 0;
        }

        sort_rectangle_coordinates(endpoints, &Endpoint::y);
        y.reserve(endpoints.size());
        y.push_back(endpoints.front().y);
        for (const auto [coordinate, index] : endpoints)
        {
            if (coordinate != y.back())
            {
                y.push_back(coordinate);
            }
            auto &opening = events[index & ~std::size_t{1}];
            if (index & 1)
            {
                opening.end = static_cast<Index>(y.size() - 1);
            }
            else
            {
                opening.begin = static_cast<Index>(y.size() - 1);
            }
        }
    }
    // 終了イベントでは端点の順位を逆にして、開始イベントと区別する。
    for (std::size_t i = 0; i < events.size(); i += 2)
    {
        events[i + 1].begin = events[i].end;
        events[i + 1].end = events[i].begin;
    }

    if constexpr (Boundary)
    {
        // 同じ座標では追加を先に処理し、接している辺を二重に数えない。
        std::ranges::sort(events, [](const Event &left, const Event &right)
                          {
                              if (left.x != right.x)
                              {
                                  return left.x < right.x;
                              }
                              return left.enter() > right.enter();
                          });
    }
    else
    {
        sort_rectangle_coordinates(events, &Event::x);
    }
    const auto length = [](std::int64_t low, std::int64_t high)
    {
        return static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
    };
    const auto measure = [&](auto covered_length, auto update_event) -> std::uint64_t
    {
        constexpr auto kMax = std::numeric_limits<std::uint64_t>::max();
        if constexpr (Boundary)
        {
            std::uint64_t measure = 0;
            for (const auto &event : events)
            {
                const auto before = covered_length();
                update_event(event);
                const auto after = covered_length();
                const auto change = event.enter() ? after - before : before - after;
                if (change > kMax - measure)
                {
                    throw std::overflow_error("rectangle_union_perimeter: perimeter overflow");
                }
                measure += change;
            }
            return measure;
        }
        else
        {
            auto previous_x = events.front().x;
            std::uint64_t area = 0;
            for (const auto &event : events)
            {
                const auto width = length(previous_x, event.x);
                const auto covered = covered_length();
                if constexpr (sizeof(Coordinate) > sizeof(std::int32_t))
                {
                    if (covered != 0 && width > (kMax - area) / covered)
                    {
                        throw std::overflow_error("rectangle_union_area: area overflow");
                    }
                }
                area += width * covered;
                previous_x = event.x;
                update_event(event);
            }
            return area;
        }
    };
#ifdef SIRKIT_RECTANGLE_COVERAGE_AVX2
    if constexpr (!Boundary)
    {
        if (use_avx2 && y.size() >= 2048 && rectangle_sweep_uses_narrow_nodes(length(y.front(), y.back()), events.size()))
        {
            RectangleCoverageTree32 tree(y);
            return measure([&] { return tree.length(); }, [&](const Event &event)
            {
                const auto [begin, end] = std::minmax(event.begin, event.end);
                tree.update(begin, end, event.enter());
            });
        }
    }
#endif
    const auto sweep = [&]<class Length>() -> std::uint64_t
    {
        struct Node
        {
            Length cover = 0;
            Length full = 0;
            Length length = 0;
        };
        std::vector<Node> tree;
        const auto intervals = y.size() - 1;
        detail::rectangle_area_workspace(intervals, 4, tree.max_size());
        const auto leaves = std::bit_ceil(intervals);
        tree.resize(leaves * 2);
        for (std::size_t i = 1; i < y.size(); ++i)
        {
            tree[leaves + i - 1].full = static_cast<Length>(length(y[i - 1], y[i]));
        }
        for (auto i = leaves - 1; i != 0; --i)
        {
            tree[i].full = tree[i * 2].full + tree[i * 2 + 1].full;
        }
        const auto pull = [&](std::size_t index)
        {
            auto &node = tree[index];
            node.length = node.cover != 0 ? node.full :
                index < leaves ? tree[index * 2].length + tree[index * 2 + 1].length : 0;
        };
        const auto update_event = [&](const Event &event)
        {
            const auto [begin, end] = std::minmax(event.begin, event.end);
            auto left = leaves + begin, right = leaves + end;
            auto first = left >> std::countr_zero(left);
            auto last = right >> std::countr_zero(right);
            const auto apply = [&](std::size_t index)
            {
                if (event.enter())
                {
                    ++tree[index].cover;
                }
                else
                {
                    --tree[index].cover;
                }
                pull(index);
            };
            while (left < right)
            {
                if (left & 1)
                {
                    apply(left++);
                }
                if (right & 1)
                {
                    apply(--right);
                }
                left >>= 1;
                right >>= 1;
            }
            // 区間の内側を更新した後、両端を含む祖先を下から更新する。
            while ((first >>= 1) != 0)
            {
                pull(first);
            }
            while ((last >>= 1) != 0)
            {
                pull(last);
            }
        };
        return measure([&] { return tree[1].length; }, update_event);
    };
    if (rectangle_sweep_uses_narrow_nodes(length(y.front(), y.back()), events.size()))
    {
        return sweep.template operator()<std::uint32_t>();
    }
    return sweep.template operator()<std::uint64_t>();
}
} // namespace detail

inline std::uint64_t rectangle_union_area(std::span<const AreaRectangle> rectangles)
{
    auto filtered = detail::prune_contained_rectangles(rectangles);
    if (!filtered.empty())
    {
        rectangles = filtered;
    }
    if (detail::rectangle_sweep_uses_compact_events(rectangles.size())
        && std::ranges::all_of(rectangles, detail::rectangle_fits_compact_event))
    {
        return detail::rectangle_union_sweep<false, false, std::int32_t, std::uint32_t>(rectangles);
    }
    return detail::rectangle_union_sweep<false>(rectangles);
}

inline std::uint64_t rectangle_union_perimeter(std::span<const AreaRectangle> rectangles)
{
    const auto vertical = detail::rectangle_union_sweep<true>(rectangles);
    const auto horizontal = detail::rectangle_union_sweep<true, true>(rectangles);
    if (horizontal > std::numeric_limits<std::uint64_t>::max() - vertical)
    {
        throw std::overflow_error("rectangle_union_perimeter: perimeter overflow");
    }
    return horizontal + vertical;
}

#endif
#ifdef SIRKIT_RECTANGLE_COVERAGE_AVX2
#undef SIRKIT_RECTANGLE_COVERAGE_AVX2
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
