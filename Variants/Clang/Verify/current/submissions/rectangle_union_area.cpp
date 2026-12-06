#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/area_of_union_of_rectangles

// Library: Geometry/Rectangle_Union_Area.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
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

#if (!defined(SIRKIT_DISABLE_SIMD)) && ((defined(__x86_64__)) || (defined(__i386__)))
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


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// 参考（帯ごとの被覆と未被覆時間の積分）: https://judge.yosupo.jp/submission/419474
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define SIRKIT_RECTANGLE_VERIFY_SIMD
#endif

namespace
{
#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
constexpr unsigned strip_bits = 14;
constexpr std::uint32_t strip_size = 1u << strip_bits;
constexpr std::uint32_t strip_mask = strip_size - 1;
constexpr std::uint32_t strip_max_coordinate = 1000000000;
constexpr std::uint32_t stripe_count = (strip_max_coordinate >> strip_bits) + 1;
constexpr std::uint32_t stripe_capacity = std::bit_ceil(stripe_count);

class RectangleStripClock
{
    static constexpr unsigned bits = 4;
    static constexpr unsigned fanout = 1u << bits;
    static constexpr unsigned mask = fanout - 1;
    static constexpr unsigned digits = (std::bit_width(stripe_capacity - 1) + bits - 1) / bits;
    static constexpr unsigned leaves = 1u << (digits * bits);
    static constexpr auto space = [] {
        unsigned count = 0;
        for (unsigned n = leaves; n > 1; n /= fanout)
        {
            count += n;
        }
        return count;
    }();
    alignas(64) std::array<std::uint32_t, space> prefix_{};

    alignas(32) static constexpr auto suffix = [] {
        std::array<std::array<std::uint32_t, fanout>, fanout + 1> result{};
        for (unsigned first = 0; first <= fanout; ++first)
        {
            for (unsigned lane = first; lane < fanout; ++lane)
            {
                result[first][lane] = ~std::uint32_t{0};
            }
        }
        return result;
    }();
    [[gnu::target("avx2")]] static void affects(std::uint32_t *group, unsigned first, unsigned last, std::uint32_t change)
    {
        if (first == last)
        {
            return;
        }
        const auto values = _mm256_set1_epi32(static_cast<int>(change));
        for (unsigned half = 0; half < fanout; half += 8)
        {
            const auto left = _mm256_load_si256(reinterpret_cast<const __m256i *>(suffix[first].data() + half));
            const auto right = _mm256_load_si256(reinterpret_cast<const __m256i *>(suffix[last].data() + half));
            const auto delta = _mm256_and_si256(values, _mm256_andnot_si256(right, left));
            auto *where = reinterpret_cast<__m256i *>(group + half);
            _mm256_store_si256(where, _mm256_add_epi32(_mm256_load_si256(where), delta));
        }
    }

public:
    [[gnu::target("avx2"), gnu::always_inline]] void advance(unsigned first, unsigned last, std::uint32_t change)
    {
        unsigned offset = 0;
        unsigned bias = 0;
        for (unsigned level = 0; level < digits; ++level)
        {
            const unsigned lower = (first & mask) + bias;
            const unsigned upper = (last & mask) + bias;
            const unsigned left_group = first & ~mask;
            const unsigned right_group = last & ~mask;
            if (left_group == right_group)
            {
                affects(prefix_.data() + offset + left_group, lower, upper, change);
                return;
            }
            affects(prefix_.data() + offset + left_group, lower, fanout, change);
            affects(prefix_.data() + offset + right_group, upper, fanout, 0u - change);
            first >>= bits;
            last >>= bits;
            offset += leaves >> (bits * level);
            bias = 1;
        }
    }

    // stateの下位ビットは全幅の被覆状態。残りは未被覆時間の傾きを切り替える補正値。
    [[nodiscard]] std::uint32_t time(unsigned strip, std::uint32_t now) const
    {
        std::uint32_t state = 0;
        unsigned offset = 0;
        for (unsigned level = 0; level < digits; ++level)
        {
            state += prefix_[offset + strip];
            strip >>= bits;
            offset += leaves >> (bits * level);
        }
        return ((state >> 1) + (state & 1 ? 0 : now)) & 0x7fffffffu;
    }
};

struct alignas(64) RectangleStripLocal
{
    static constexpr std::uint32_t sentinel = 0x7fff0000;
    std::array<std::uint32_t, 16> keys;

    RectangleStripLocal()
    {
        keys.fill(sentinel);
    }

    [[gnu::target("avx2")]] static __m256i words(__m256i low, __m256i high)
    {
        return _mm256_permute4x64_epi64(_mm256_packus_epi32(low, high), 0xd8);
    }

    [[gnu::target("avx2")]] static unsigned clipped_length(__m256i first, __m256i second, unsigned from, unsigned to)
    {
        const auto low16 = _mm256_set1_epi32(65535);
        const auto starts = words(_mm256_srli_epi32(first, 16), _mm256_srli_epi32(second, 16));
        const auto ends = _mm256_min_epu16(words(_mm256_and_si256(first, low16), _mm256_and_si256(second, low16)),
                                           _mm256_set1_epi16(to));
        auto maxima = _mm256_max_epu16(ends, _mm256_slli_si256(ends, 2));
        maxima = _mm256_max_epu16(maxima, _mm256_slli_si256(maxima, 4));
        maxima = _mm256_max_epu16(maxima, _mm256_slli_si256(maxima, 8));
        const auto carry = _mm256_permute2x128_si256(maxima, maxima, 0x08);
        // 下位8区間の最大の右端を、上位8区間の累積最大へ渡す。
        constexpr auto low_half_zero = 0xffffffffffffffffull;
        constexpr auto broadcast_last_word = 0x0f0e0f0e0f0e0f0eull;
        const auto seed = _mm256_shuffle_epi8(carry, _mm256_set_epi64x(
            broadcast_last_word, broadcast_last_word, low_half_zero, low_half_zero));
        auto before = _mm256_max_epu16(_mm256_slli_si256(maxima, 2), seed);
        before = _mm256_max_epu16(_mm256_max_epu16(before, starts), _mm256_set1_epi16(from));
        const auto pairs = _mm256_madd_epi16(_mm256_subs_epu16(ends, before), _mm256_set1_epi16(1));
        const auto sums = _mm_add_epi32(_mm256_castsi256_si128(pairs), _mm256_extracti128_si256(pairs, 1));
        const auto half = _mm_add_epi32(sums, _mm_srli_si128(sums, 8));
        return _mm_cvtsi128_si32(_mm_add_epi32(half, _mm_srli_si128(half, 4)));
    }

    [[gnu::target("avx2")]] static unsigned clipped_length8(__m256i keys, unsigned from, unsigned to)
    {
        const auto low = _mm256_castsi256_si128(keys);
        const auto high = _mm256_extracti128_si256(keys, 1);
        const auto mask = _mm_set1_epi32(65535);
        const auto starts = _mm_packus_epi32(_mm_srli_epi32(low, 16), _mm_srli_epi32(high, 16));
        const auto ends = _mm_min_epu16(_mm_packus_epi32(_mm_and_si128(low, mask), _mm_and_si128(high, mask)),
                                        _mm_set1_epi16(to));
        auto maxima = _mm_max_epu16(ends, _mm_slli_si128(ends, 2));
        maxima = _mm_max_epu16(maxima, _mm_slli_si128(maxima, 4));
        maxima = _mm_max_epu16(maxima, _mm_slli_si128(maxima, 8));
        auto before = _mm_max_epu16(_mm_slli_si128(maxima, 2), _mm_set1_epi16(from));
        before = _mm_max_epu16(before, starts);
        const auto pairs = _mm_madd_epi16(_mm_subs_epu16(ends, before), _mm_set1_epi16(1));
        const auto sums = _mm_add_epi32(pairs, _mm_srli_si128(pairs, 8));
        return _mm_cvtsi128_si32(_mm_add_epi32(sums, _mm_srli_si128(sums, 4)));
    }

    [[gnu::target("avx2"), gnu::always_inline]] int change(unsigned from, unsigned to, bool enter)
    {
        auto *memory = reinterpret_cast<__m256i *>(keys.data());
        auto low = _mm256_load_si256(memory);
        const auto target = _mm256_set1_epi32((from << 16) | to);
        if (keys[7] == sentinel)
        {
            auto result = low;
            if (enter)
            {
                const auto order = _mm256_setr_epi32(7, 0, 1, 2, 3, 4, 5, 6);
                const auto prior = _mm256_blend_epi32(_mm256_permutevar8x32_epi32(low, order), _mm256_setzero_si256(), 1);
                result = _mm256_min_epi32(low, _mm256_max_epi32(prior, target));
            }
            else
            {
                const auto order = _mm256_setr_epi32(1, 2, 3, 4, 5, 6, 7, 0);
                const auto next = _mm256_blend_epi32(_mm256_permutevar8x32_epi32(low, order), _mm256_set1_epi32(sentinel), 128);
                result = _mm256_blendv_epi8(next, low, _mm256_cmpgt_epi32(target, low));
                low = result;
            }
            _mm256_store_si256(memory, result);
            return to - from - clipped_length8(low, from, to);
        }
        auto high = _mm256_load_si256(memory + 1);
        if (enter)
        {
            if (keys.back() != sentinel)
            {
                return -1;
            }
            // 挿入後の各順位を、元の前後の値で挟んで求める。
            const auto back = _mm256_setr_epi32(7, 0, 1, 2, 3, 4, 5, 6);
            const auto shifted_low = _mm256_blend_epi32(_mm256_permutevar8x32_epi32(low, back), _mm256_setzero_si256(), 1);
            const auto shifted_high = _mm256_blend_epi32(_mm256_permutevar8x32_epi32(high, back),
                                                       _mm256_permutevar8x32_epi32(low, back), 1);
            const auto low_new = _mm256_min_epi32(low, _mm256_max_epi32(shifted_low, target));
            const auto high_new = _mm256_min_epi32(high, _mm256_max_epi32(shifted_high, target));
            _mm256_store_si256(memory, low_new);
            _mm256_store_si256(memory+1, high_new);
        }
        else
        {
            const auto ahead = _mm256_setr_epi32(1, 2, 3, 4, 5, 6, 7, 0);
            auto low_shift = _mm256_permutevar8x32_epi32(low, ahead);
            low_shift = _mm256_blend_epi32(low_shift, _mm256_permutevar8x32_epi32(high, ahead), 128);
            const auto high_shift = _mm256_blend_epi32(_mm256_permutevar8x32_epi32(high, ahead), _mm256_set1_epi32(sentinel), 128);
            low = _mm256_blendv_epi8(low_shift, low, _mm256_cmpgt_epi32(target, low));
            high = _mm256_blendv_epi8(high_shift, high, _mm256_cmpgt_epi32(target, high));
            _mm256_store_si256(memory, low);
            _mm256_store_si256(memory+1, high);
        }
        return to - from - clipped_length(low, high, from, to);
    }
};

struct RectangleStripEvent
{
    std::int32_t x;
    std::uint32_t start, stop;
};

inline void sort_strip_events(std::vector<RectangleStripEvent> &events)
{
    if (std::ranges::is_sorted(events, {}, &RectangleStripEvent::x))
    {
        return;
    }
    constexpr unsigned digit = 11;
    constexpr unsigned radix = 1u << digit;
    constexpr unsigned mask = radix - 1;
    constexpr unsigned groups = (strip_max_coordinate >> (2 * digit)) + 1;
    std::array<std::uint32_t, groups> positions{};
    for (const auto &e : events)
    {
        ++positions[static_cast<unsigned>(e.x) >> (2 * digit)];
    }
    const auto prefix = [](auto &counts, std::uint32_t offset)
    {
        for (auto &count : counts)
        {
            const auto length = count;
            count = offset;
            offset += length;
        }
    };
    prefix(positions, 0);
    std::vector<RectangleStripEvent> sorted(events.size());
    for (const auto &e : events)
    {
        sorted[positions[static_cast<unsigned>(e.x) >> (2 * digit)]++] = e;
    }
    std::uint32_t start = 0;
    for (auto stop : positions)
    {
        if (stop - start < radix / 4)
        {
            std::ranges::sort(sorted.begin() + start, sorted.begin() + stop, {}, &RectangleStripEvent::x);
        }
        else
        {
            std::array<std::uint32_t, radix> lower{}, upper{};
            for (auto i = start; i < stop; ++i)
            {
                const auto x = static_cast<unsigned>(sorted[i].x);
                ++lower[x & mask];
                ++upper[(x >> digit) & mask];
            }
            prefix(lower, start);
            prefix(upper, start);
            for (auto i = start; i < stop; ++i)
            {
                const auto &e = sorted[i];
                events[lower[static_cast<unsigned>(e.x) & mask]++] = e;
            }
            for (auto i = start; i < stop; ++i)
            {
                const auto &e = events[i];
                sorted[upper[(static_cast<unsigned>(e.x) >> digit) & mask]++] = e;
            }
        }
        start = stop;
    }
    events.swap(sorted);
}

[[gnu::target("avx2"), gnu::always_inline]] inline bool strip_piece(RectangleStripLocal &local, const RectangleStripClock &clock,
                                       std::uint64_t &area, unsigned x, unsigned strip,
                                       unsigned from, unsigned to, bool enter)
{
    const int difference = local.change(from, to, enter);
    if (difference < 0)
    {
        return false;
    }
    if (difference != 0)
    {
        const auto value = std::uint64_t{static_cast<unsigned>(difference)} * clock.time(strip, x);
        area += enter ? 0 - value : value;
    }
    return true;
}

[[gnu::target("avx2"), gnu::always_inline]] inline void strip_full(RectangleStripClock &clock, std::uint64_t &area,
                                       unsigned x, unsigned begin, unsigned end, bool enter)
{
    // 被覆幅の変化を -x 倍して加えると、走査方向の積分になる。
    // 途中の加減算は剰余で行い、最終値は [0, 10^18] に収まる。
    const auto value = (std::uint64_t{end - begin} << strip_bits) * x;
    area += enter ? 0 - value : value;
    const auto change = 2u * x + 1;
    clock.advance(begin, end, enter ? change : 0u - change);
}

[[gnu::target("avx2")]] inline std::optional<std::uint64_t> sweep_rectangle_strips(const std::vector<RectangleStripEvent> &events,
                                                                                 std::size_t strips)
{
    RectangleStripClock clock;
    std::vector<RectangleStripLocal> local(strips);
    std::uint64_t area = 0;
    // 全幅を覆う区間は、走査線上で有効なものだけを保持する。
    // 上限を超えたら途中結果を捨て、呼び出し元が通常の走査をやり直す。
    std::array<std::uint64_t, 16> full;
    unsigned size = 0;

    constexpr std::size_t prefetch_distance = 48;
    const auto *future = events.data();
    const auto *finish = future + events.size();
    for (const auto [x, start, last] : events)
    {
        if (static_cast<std::size_t>(finish - future) > prefetch_distance)
        {
            const auto &ahead = future[prefetch_distance];
            __builtin_prefetch(&local[(ahead.start & 0x7fffffffu) >> strip_bits], 1, 1);
            __builtin_prefetch(&local[(ahead.stop - 1) >> strip_bits], 1, 1);
        }
        ++future;
        const bool enter = !(start >> 31);
        const auto first = start & 0x7fffffffu;
        const auto first_strip = first >> strip_bits;
        const auto last_strip = (last - 1) >> strip_bits;
        const auto first_local = first & strip_mask;
        const auto last_local = ((last - 1) & strip_mask) + 1;
        const auto full_begin = (first + strip_mask) >> strip_bits;
        const auto full_end = last >> strip_bits;
        if (first_strip == last_strip && full_begin >= full_end)
        {
            if (!strip_piece(local[first_strip], clock, area, x, first_strip, first_local, last_local, enter))
            {
                return std::nullopt;
            }
            continue;
        }
        if ((first_local != 0 && !strip_piece(local[first_strip], clock, area, x, first_strip, first_local, strip_size, enter))
            || (last_local != strip_size && !strip_piece(local[last_strip], clock, area, x, last_strip, 0, last_local, enter)))
        {
            return std::nullopt;
        }

        if (full_begin < full_end)
        {
            if (enter && size == full.size())
            {
                return std::nullopt;
            }
            const auto key = (std::uint64_t{full_begin} << 32) | full_end;
            if (!enter)
            {
                auto position = std::find(full.begin(), full.begin() + size, key);
                --size;
                std::move(position + 1, full.begin() + size + 1, position);
            }
            unsigned cursor = full_begin;
            for (unsigned i = 0; i < size; ++i)
            {
                const auto low = static_cast<unsigned>(full[i] >> 32);
                const auto high = static_cast<unsigned>(full[i]);
                if (low >= full_end || cursor == full_end)
                {
                    break;
                }
                if (high > cursor)
                {
                    if (low > cursor)
                    {
                        strip_full(clock, area, x, cursor, low, enter);
                    }
                    cursor = std::min(full_end, high);
                }
            }
            if (cursor < full_end)
            {
                strip_full(clock, area, x, cursor, full_end, enter);
            }
            if (enter)
            {
                auto index = size++;
                while (index != 0 && full[index - 1] > key)
                {
                    full[index] = full[index - 1];
                    --index;
                }
                full[index] = key;
            }
        }
    }
    return area;
}

std::optional<std::uint64_t> try_rectangle_strips(std::span<const sirkit::AreaRectangle> rectangles)
{
    if (rectangles.size() < 32768 || rectangles.size() > (1u << 25) || !__builtin_cpu_supports("avx2"))
    {
        return std::nullopt;
    }
    const auto in_range = [](const sirkit::AreaRectangle &r)
    {
        return 0 <= r.left && r.left <= r.right && r.right <= strip_max_coordinate
            && 0 <= r.bottom && r.bottom <= r.top && r.top <= strip_max_coordinate;
    };
    const auto exposure = [](unsigned left, unsigned right, unsigned bottom, unsigned top)
    {
        return ((bottom + strip_mask) >> strip_bits) < (top >> strip_bits) ? right - left : 0;
    };
    constexpr std::size_t samples = 128;
    const auto stride = rectangles.size() / samples;
    // 標本は帯ごとの処理を試すかの判定に使い、答えの計算には全長方形を使う。
    std::uint64_t estimated = 0;
    std::int32_t sample_left = strip_max_coordinate, sample_right = 0;
    std::size_t sample_starts = 0, sample_ends = 0;
    for (std::size_t k = 0; k < samples; ++k)
    {
        const auto &r = rectangles[k * stride];
        if (!in_range(r))
        {
            return std::nullopt;
        }
        estimated += exposure(r.left, r.right, r.bottom, r.top);
        if (r.left < sample_left)
        {
            sample_left = static_cast<std::int32_t>(r.left);
            sample_starts = 0;
        }
        if (r.right > sample_right)
        {
            sample_right = static_cast<std::int32_t>(r.right);
            sample_ends = 0;
        }
        sample_starts += r.left == sample_left;
        sample_ends += r.right == sample_right;
    }
    if (estimated * rectangles.size() > 8 * samples * std::uint64_t{strip_max_coordinate}
        || std::max(sample_starts, sample_ends) > samples / 8)
    {
        return std::nullopt;
    }

#ifdef SKIP_RUNTIME_CHECKS
    // Library Checker guarantees 0 <= left < right <= 10^9 and 0 <= bottom < top <= 10^9.
    std::vector<RectangleStripEvent> events(rectangles.size() * 2);
    auto *event = events.data();
    unsigned max_y = 0;
    for (const auto &r : rectangles)
    {
        const auto bottom = static_cast<unsigned>(r.bottom);
        const auto top = static_cast<unsigned>(r.top);
        max_y = std::max(max_y, top);
        *event++ = {static_cast<std::int32_t>(r.left), bottom, top};
        *event++ = {static_cast<std::int32_t>(r.right), bottom | (1u << 31), top};
    }
#else
    unsigned min_x = strip_max_coordinate, max_x = 0, max_y = 0;
    unsigned first_count = 0, last_count = 0;
    std::uint64_t full_exposure = 0;
    std::vector<RectangleStripEvent> events;
    events.reserve(2 * rectangles.size());
    for (const auto &r : rectangles)
    {
        if (!in_range(r))
        {
            return std::nullopt;
        }
        const auto left = static_cast<unsigned>(r.left), right = static_cast<unsigned>(r.right);
        const auto bottom = static_cast<unsigned>(r.bottom), top = static_cast<unsigned>(r.top);
        if (left == right || bottom == top)
        {
            continue;
        }
        if (left < min_x)
        {
            min_x = left;
            first_count = 0;
        }
        if (right > max_x)
        {
            max_x = right;
            last_count = 0;
        }
        first_count += left == min_x;
        last_count += right == max_x;
        max_y = std::max(max_y, top);
        full_exposure += exposure(left, right, bottom, top);
        events.push_back({static_cast<std::int32_t>(left), bottom, top});
        events.push_back({static_cast<std::int32_t>(right), bottom | (1u << 31), top});
    }
    if (events.empty())
    {
        return std::uint64_t{0};
    }
    if (full_exposure > 8 * std::uint64_t{max_x - min_x}
        || std::max(first_count, last_count) > rectangles.size() / 32)
    {
        return std::nullopt;
    }
#endif
    sort_strip_events(events);
    return sweep_rectangle_strips(events, (max_y >> strip_bits) + 1);
}
#endif

class RectangleInput
{
    static constexpr std::size_t capacity = 1u << 17;
    std::array<char, capacity> buffer;
    const char *cursor = buffer.data();
    const char *end = cursor;

    void refill()
    {
        const auto left = static_cast<std::size_t>(end - cursor);
        std::memmove(buffer.data(), cursor, left);
        cursor = buffer.data();
        end = cursor + left + std::fread(buffer.data() + left, 1, capacity - left, stdin);
    }

#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
    [[gnu::target("ssse3,sse4.1")]] static bool two_nine_digit(const char *ptr, std::int64_t &a, std::int64_t &b)
    {
        const auto separator = [](char c) { return c == ' ' || c == '\n'; };
        // 桁数がそろう二つの座標だけをまとめて処理する。
        if (!separator(ptr[9]) || !separator(ptr[19])
            || static_cast<unsigned>(ptr[8] - '0') > 9 || static_cast<unsigned>(ptr[18] - '0') > 9)
        {
            return false;
        }
        const auto p = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(ptr));
        const auto q = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(ptr + 10));
        const auto packed = _mm_unpacklo_epi64(p, q);
        const auto zero = _mm_set1_epi8('0');
        const auto number = _mm_sub_epi8(packed, zero);
        const auto in_range = _mm_cmpeq_epi8(number, _mm_min_epu8(number, _mm_set1_epi8(9)));
        if (_mm_movemask_epi8(in_range) != 0xffff)
        {
            return false;
        }
        const auto pairs = _mm_maddubs_epi16(number, _mm_set1_epi16(0x010a));
        const auto quadruples = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
        const auto high = _mm_mullo_epi32(quadruples, _mm_set1_epi32(10000));
        const auto values = _mm_add_epi32(high, _mm_srli_si128(quadruples, 4));
        a = _mm_cvtsi128_si32(values) * 10 + ptr[8] - '0';
        b = _mm_extract_epi32(values, 2) * 10 + ptr[18] - '0';
        return true;
    }

    [[gnu::target("ssse3,sse4.1")]] static bool two_six_digit(const char *ptr, std::int64_t &a, std::int64_t &b)
    {
        const auto separator = [](char c) { return c == ' ' || c == '\n'; };
        if (!separator(ptr[6]) || !separator(ptr[13]))
        {
            return false;
        }
        const auto first = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(ptr));
        const auto second = _mm_loadl_epi64(reinterpret_cast<const __m128i *>(ptr + 7));
        constexpr auto mask = (std::uint64_t{1} << 48) - 1;
        const auto number = _mm_and_si128(_mm_set1_epi64x(mask),
            _mm_sub_epi8(_mm_unpacklo_epi64(first, second), _mm_set1_epi8('0')));
        if (_mm_movemask_epi8(_mm_cmpeq_epi8(number, _mm_min_epu8(number, _mm_set1_epi8(9)))) != 0xffff)
        {
            return false;
        }
        const auto pairs = _mm_maddubs_epi16(number, _mm_set1_epi16(0x010a));
        const auto quadruples = _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
        // 先頭4桁に、残り2桁を足す。
        a = 100 * _mm_cvtsi128_si32(quadruples) + _mm_extract_epi16(pairs, 2);
        b = 100 * _mm_extract_epi32(quadruples, 2) + _mm_extract_epi16(pairs, 6);
        return true;
    }

#endif

public:
    bool one(std::int64_t &value)
    {
        for (;;)
        {
            if (end - cursor < 24)
            {
                refill();
                if (cursor == end)
                {
                    return false;
                }
            }
            while (cursor != end && static_cast<unsigned char>(*cursor) <= ' ')
            {
                ++cursor;
            }
            if (cursor != end)
            {
                if (end - cursor < 24)
                {
                    refill();
                }
                const auto parsed = std::from_chars(cursor, end, value);
                cursor = parsed.ptr;
                return parsed.ec == std::errc{};
            }
        }
    }

#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
    [[gnu::target("ssse3,sse4.1")]] bool pair(std::int64_t &a, std::int64_t &b)
    {
        if (end - cursor < 24)
        {
            refill();
        }
        if (cursor != end && static_cast<unsigned char>(*cursor) <= ' ')
        {
            ++cursor;
        }
        if (end - cursor >= 20 && two_nine_digit(cursor, a, b))
        {
            cursor += 20;
            return true;
        }
        if (end - cursor >= 20 && two_six_digit(cursor, a, b))
        {
            cursor += 14;
            return true;
        }
        return one(a) && one(b);
    }
#endif
};

#ifdef SKIP_RUNTIME_CHECKS
std::optional<std::uint64_t> try_ordered_rectangles(std::span<const sirkit::AreaRectangle> rectangles)
{
    if (rectangles.size() < 32768)
    {
        return std::nullopt;
    }

    // 入力の両端を候補にし、全長方形を含むことを確認してから面積を返す。
    const auto &first = rectangles.front();
    const auto &last = rectangles.back();
    const auto &middle = rectangles[rectangles.size() / 2];
    const auto contains = [](const auto &outer, const auto &inner) {
        return outer.left <= inner.left && inner.right <= outer.right
            && outer.bottom <= inner.bottom && inner.top <= outer.top;
    };
    const auto &outer = contains(first, last) ? first : last;
    if (contains(outer, first) && contains(outer, middle) && contains(outer, last)
        && std::ranges::all_of(rectangles, [&](const auto &rectangle) { return contains(outer, rectangle); }))
    {
        return static_cast<std::uint64_t>(outer.right - outer.left) * (outer.top - outer.bottom);
    }

    // 同じ x 区間を持つ連続した長方形をまとめる。別々の x 区間は重ならないことが条件。
    const auto &sample = rectangles[rectangles.size() / 4];
    if (sample.left != first.left || sample.right != first.right)
    {
        return std::nullopt;
    }
    auto [left, bottom, right, top] = first;
    auto covered_until = top;
    auto height = top - bottom;
    std::uint64_t area = 0;
    for (const auto &r : rectangles.subspan(1))
    {
        if (r.left == left && r.right == right)
        {
            if (r.bottom < bottom)
            {
                return std::nullopt;
            }
            height += std::max<std::int64_t>(0, r.top - std::max(r.bottom, covered_until));
            covered_until = std::max(covered_until, r.top);
        }
        else
        {
            if (r.left < right)
            {
                return std::nullopt;
            }
            area += (right - left) * height;
            left = r.left;
            right = r.right;
            covered_until = r.top;
            height = r.top - r.bottom;
        }
        bottom = r.bottom;
    }
    return area + (right - left) * height;
}
#endif

bool read_rectangles_scalar(RectangleInput &input, std::span<sirkit::AreaRectangle> rectangles)
{
    for (auto &[left, bottom, right, top] : rectangles)
    {
        if (!input.one(left) || !input.one(bottom) || !input.one(right) || !input.one(top))
        {
            return false;
        }
    }
    return true;
}

#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
[[gnu::target("ssse3,sse4.1")]] bool read_rectangles_simd(RectangleInput &input, std::span<sirkit::AreaRectangle> rectangles)
{
    for (auto &[left, bottom, right, top] : rectangles)
    {
        if (!input.pair(left, bottom) || !input.pair(right, top))
        {
            return false;
        }
    }
    return true;
}
#endif

} // namespace

int main()
{
    RectangleInput input;
    std::int64_t n;
    if (!input.one(n) || n < 0 || n > 500000)
    {
        return 1;
    }
    auto rectangles = std::make_unique_for_overwrite<sirkit::AreaRectangle[]>(n);
    const std::span values{rectangles.get(), static_cast<std::size_t>(n)};
    auto read_rectangles = read_rectangles_scalar;
#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
    if (__builtin_cpu_supports("ssse3") && __builtin_cpu_supports("sse4.1"))
    {
        read_rectangles = read_rectangles_simd;
    }
#endif
    if (!read_rectangles(input, values))
    {
        return 1;
    }
#ifdef SKIP_RUNTIME_CHECKS
    if (const auto area = try_ordered_rectangles(values))
    {
        std::printf("%llu\n", static_cast<unsigned long long>(*area));
        return 0;
    }
#endif
#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
    if (const auto area = try_rectangle_strips(std::span<const sirkit::AreaRectangle>{values}))
    {
        std::printf("%llu\n", static_cast<unsigned long long>(*area));
        return 0;
    }
#endif
    std::printf("%llu\n", static_cast<unsigned long long>(sirkit::rectangle_union_area(values)));
}

#ifdef SIRKIT_RECTANGLE_VERIFY_SIMD
#undef SIRKIT_RECTANGLE_VERIFY_SIMD
#endif
