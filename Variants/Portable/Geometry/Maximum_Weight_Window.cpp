// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Geometry/Maximum_Weight_Window.cpp
// 参考（配置の条件と走査）: https://atcoder.jp/contests/abc327/editorial/7579
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/maximum_weight_window.md
//
// API一覧
// WeightedWindowPoint{x,y,weight}: 座標はint32_t、重みはint64_t。座標の重複と負の重みを許す。
// maximum_weight_window(points,width,height): 半開長方形に含まれる点の重みの和を最大化する。
// WeightedWindowMaximum{weight,left,bottom}: 最大値と左下の整数座標。どれもint64_t。空の入力では全て0。
// 幅と高さは正のuint32_t。点数nはINT_MAX/2以下、重みの絶対値の和はINT64_MAX以下。
// O(1+n log(n+1))時間、O(n+1)追加領域。SKIP_RUNTIME_CHECKSで幅と高さの検査を省く。
//
// [同梱の基数ソート]
// [再利用作業領域]
// RadixSortWorkspace<T>(): boolを除く8/16/32/64bit整数用の再利用作業領域。
// sort(values): 符号付きも全域で安定昇順ソート。B=sizeof(T)としてO(Bn)、追加領域O(n)。
// sort(values,maximum): 同じ処理。全要素<=maximumが前提で、通常処理中に検査する。
// reserve(n): n要素分の作業領域を予約。capacity(): 現在の予約要素数。
// release(): 作業領域を解放する。sortはvaluesの容量・要素の保管先を変えない。
//
// [値の整列]
// RadixSort(values): 符号付きも全域で安定昇順ソート、O(sizeof(T)*n)時間・O(n)追加領域。
// RadixSort(values,maximum): 同じ処理。全要素<=maximumが前提（負の値・負のmaximumも可）。
// valuesの容量・要素の保管先は不変。型Tはboolを除く8/16/32/64bit整数。
//
// [添字の整列]
// RadixSortOrder(values): 昇順の元添字列を返す。同値は元の順、入力不変。
// boolを除く8/16/32/64bit整数。O(sizeof(T)*n)時間・O(n)追加領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif
#include <span>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RADIX_SORT_DETAIL_DEFINED
#define SIRKIT_RADIX_SORT_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
template <class T>
concept RadixInteger = std::integral<T> && !std::same_as<T, bool> &&
    !std::is_const_v<T> && !std::is_volatile_v<T> &&
    (sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 || sizeof(T) == 8) &&
    std::numeric_limits<std::make_unsigned_t<T>>::digits == sizeof(T) * 8;

template <RadixInteger T> struct RadixSortDetail {
    using Unsigned = std::make_unsigned_t<T>;
    static constexpr std::size_t bytes = sizeof(T);
    static constexpr std::size_t small_limit = 64;
    using Histogram = std::array<std::array<std::size_t, 256>, bytes>;

    static Unsigned key(T value) noexcept {
        Unsigned result = static_cast<Unsigned>(value);
        if constexpr (std::is_signed_v<T>) result ^= Unsigned{1} << (bytes * 8 - 1);
        return result;
    }
    template <bool HasMaximum> static void check(T value, [[maybe_unused]] T maximum) {
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum) {
            if (value > maximum) throw std::out_of_range("RadixSort: value exceeds maximum");
        }
#else
        (void)value;
#endif
    }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
    // 順序と変動ビットを4要素ずつ求め、端数は標準の整数演算で処理する。
    template <bool HasMaximum>
    [[gnu::target("avx2")]]
    static Unsigned scan_avx2(const std::vector<T>& values, T maximum, bool& ordered, bool& reversed) {
        const auto first = std::bit_cast<std::int64_t>(values.front());
        const __m256i first_vector = _mm256_set1_epi64x(first);
        const __m256i sign = _mm256_set1_epi64x(std::numeric_limits<std::int64_t>::min());
        __m256i differences = _mm256_setzero_si256();
        __m256i greater = _mm256_setzero_si256(), less = _mm256_setzero_si256();
#ifndef SKIP_RUNTIME_CHECKS
        __m256i too_large = _mm256_setzero_si256();
        __m256i maximum_vector = _mm256_set1_epi64x(std::bit_cast<std::int64_t>(maximum));
        if constexpr (std::is_unsigned_v<T>) maximum_vector = _mm256_xor_si256(maximum_vector, sign);
#else
        (void)maximum;
#endif
        check<HasMaximum>(values.front(), maximum);
        std::size_t i = 1;
        for (; i + 4 <= values.size(); i += 4) {
            __m256i current = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i));
            __m256i previous = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values.data() + i - 1));
            differences = _mm256_or_si256(differences, _mm256_xor_si256(current, first_vector));
            if constexpr (std::is_unsigned_v<T>) {
                current = _mm256_xor_si256(current, sign);
                previous = _mm256_xor_si256(previous, sign);
            }
            greater = _mm256_or_si256(greater, _mm256_cmpgt_epi64(previous, current));
            less = _mm256_or_si256(less, _mm256_cmpgt_epi64(current, previous));
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr (HasMaximum)
                too_large = _mm256_or_si256(too_large, _mm256_cmpgt_epi64(current, maximum_vector));
#endif
        }
#ifndef SKIP_RUNTIME_CHECKS
        if constexpr (HasMaximum)
            if (!_mm256_testz_si256(too_large, too_large))
                throw std::out_of_range("RadixSort: value exceeds maximum");
#endif
        ordered = _mm256_testz_si256(greater, greater);
        reversed = _mm256_testz_si256(less, less);
        std::array<std::uint64_t, 4> lanes;
        _mm256_storeu_si256(reinterpret_cast<__m256i*>(lanes.data()), differences);
        Unsigned different = lanes[0] | lanes[1] | lanes[2] | lanes[3];
        for (; i < values.size(); ++i) {
            check<HasMaximum>(values[i], maximum);
            ordered &= values[i - 1] <= values[i];
            reversed &= values[i - 1] >= values[i];
            different |= key(values[i]) ^ key(values.front());
        }
        return different;
    }
    static bool supports_avx2() noexcept {
        // コンパイラが初期化したCPU情報を参照する。
        return __builtin_cpu_supports("avx2");
    }
#endif
    template <bool HasMaximum>
    static Unsigned histogram(const std::vector<T>& values, Histogram& counts, T maximum, bool& ordered, bool& reversed) {
        if constexpr (bytes < 8) {
            counts = {};
            const Unsigned first = key(values.front());
            Unsigned different = 0;
            T previous = values.front();
            ordered = reversed = true;
            for (T value : values) {
                check<HasMaximum>(value, maximum);
                ordered &= previous <= value;
                reversed &= previous >= value;
                previous = value;
                Unsigned encoded = key(value);
                different |= encoded ^ first;
#if defined(__GNUC__) && !defined(__clang__)
                if constexpr (bytes == 4) {
                    ++counts[0][encoded & Unsigned{255}];
                    ++counts[1][(encoded >> 8) & Unsigned{255}];
                    ++counts[2][(encoded >> 16) & Unsigned{255}];
                    ++counts[3][(encoded >> 24) & Unsigned{255}];
                } else
#endif
                {
                    for (std::size_t byte = 0; byte < bytes; ++byte) {
                        ++counts[byte][encoded & Unsigned{255}];
                        if constexpr (bytes > 1) encoded >>= 8;
                    }
                }
            }
            return different;
        } else {
            const Unsigned first = key(values.front());
            Unsigned different = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
            if (values.size() >= 128 && supports_avx2())
                different = scan_avx2<HasMaximum>(values, maximum, ordered, reversed);
            else
#endif
            {
                T previous = values.front();
                ordered = reversed = true;
                for (T value : values) {
                    check<HasMaximum>(value, maximum);
                    ordered &= previous <= value;
                    reversed &= previous >= value;
                    previous = value;
                    different |= key(value) ^ first;
                }
            }
            // 整列済みなら集計しない。散布する上位バイト数は差分から決める。
            if (ordered || reversed) return different;
            counts = {};
            if constexpr (bytes > 4) {
                const std::size_t active = (std::bit_width(different) + 7) / 8;
                if (active <= 4) {
                    for (T value : values) {
                        const Unsigned encoded = key(value);
                        ++counts[0][encoded & Unsigned{255}];
                        if (active > 1) ++counts[1][(encoded >> 8) & Unsigned{255}];
                        if (active > 2) ++counts[2][(encoded >> 16) & Unsigned{255}];
                        if (active > 3) ++counts[3][(encoded >> 24) & Unsigned{255}];
                    }
                    return different;
                }
            }
            for (T value : values) {
                Unsigned encoded = key(value);
                for (std::size_t byte = 0; byte < bytes; ++byte) {
                    ++counts[byte][encoded & Unsigned{255}];
                    if constexpr (bytes > 1) encoded >>= 8;
                }
            }
            return different;
        }
    }
    static void prefix(std::array<std::size_t, 256>& counts) noexcept {
        std::size_t offset = 0;
        for (auto& count : counts) {
            const auto current = count;
            count = offset;
            offset += current;
        }
    }
    template <bool HasMaximum>
    static void sort(std::vector<T>& values, std::vector<T>& buffer, T maximum) {
        const std::size_t n = values.size();
        if (n <= small_limit) {
            if (n) check<HasMaximum>(values[0], maximum);
            for (std::size_t i = 1; i < n; ++i) {
                const T value = values[i];
                check<HasMaximum>(value, maximum);
                std::size_t j = i;
                for (; j && value < values[j - 1]; --j) values[j] = values[j - 1];
                values[j] = value;
            }
            return;
        }
        Histogram counts;
        bool ordered, reversed;
        const Unsigned different = histogram<HasMaximum>(values, counts, maximum, ordered, reversed);
        if (ordered) return;
        if (reversed) {
            std::reverse(values.begin(), values.end());
            return;
        }
        buffer.resize(n);
        T* source = values.data();
        T* destination = buffer.data();
        for (std::size_t byte = 0; byte < bytes; ++byte) {
            const std::size_t shift = byte * 8;
            if (((different >> shift) & Unsigned{255}) == 0) continue;
            auto& offsets = counts[byte];
            prefix(offsets);
            for (std::size_t i = 0; i < n; ++i) {
                const T value = source[i];
                const auto bucket = static_cast<std::size_t>((key(value) >> shift) & Unsigned{255});
                destination[offsets[bucket]++] = value;
            }
            std::swap(source, destination);
        }
        if (source != values.data()) std::copy_n(source, n, values.data());
    }
};
} // namespace reinsirk::detail
#endif

#ifndef SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
#define SIRKIT_RADIX_SORT_WORKSPACE_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> class RadixSortWorkspace {
    std::vector<T> buffer_;
public:
    void sort(std::vector<T>& values) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<false>(values, buffer_, T{});
    }
    void sort(std::vector<T>& values, T maximum) {
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>::template sort<true>(values, buffer_, maximum);
    }
    void reserve(std::size_t count) { buffer_.reserve(count); }
    std::size_t capacity() const noexcept { return buffer_.capacity(); }
    void release() noexcept { std::vector<T>().swap(buffer_); }
};
#endif

#ifndef SIRKIT_RADIX_SORT_DEFINED
#define SIRKIT_RADIX_SORT_DEFINED
// 小配列は確保せず挿入ソート。整列済みは変更せず、一定のbyteは散布を省く。
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values);
}
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> void RadixSort(std::vector<T>& values, T maximum) {
    RadixSortWorkspace<T> workspace;
    workspace.sort(values, maximum);
}
#endif

#ifndef SIRKIT_RADIX_SORT_ORDER_DEFINED
#define SIRKIT_RADIX_SORT_ORDER_DEFINED
template </*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixInteger T> std::vector<std::size_t> RadixSortOrder(const std::vector<T>& values) {
    using Detail = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::RadixSortDetail<T>;
    using Unsigned = typename Detail::Unsigned;
    const std::size_t n = values.size();
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (n <= Detail::small_limit) {
        for (std::size_t i = 1; i < n; ++i) {
            const std::size_t index = order[i];
            std::size_t j = i;
            for (; j && values[index] < values[order[j - 1]]; --j) order[j] = order[j - 1];
            order[j] = index;
        }
        return order;
    }
    typename Detail::Histogram counts;
    bool ordered, reversed;
    const Unsigned different = Detail::template histogram<false>(values, counts, T{}, ordered, reversed);
    if (ordered) return order;
    if (reversed) {
        // 同じ値の区間内は元の添字順を保つ。
        std::size_t output = 0, end = n;
        while (end) {
            std::size_t begin = end - 1;
            while (begin && values[begin - 1] == values[end - 1]) --begin;
            for (std::size_t i = begin; i < end; ++i) order[output++] = i;
            end = begin;
        }
        return order;
    }
    std::vector<std::size_t> buffer(n);
    for (std::size_t byte = 0; byte < Detail::bytes; ++byte) {
        const std::size_t shift = byte * 8;
        if (((different >> shift) & Unsigned{255}) == 0) continue;
        auto& offsets = counts[byte];
        Detail::prefix(offsets);
        for (std::size_t index : order) {
            const auto bucket = static_cast<std::size_t>((Detail::key(values[index]) >> shift) & Unsigned{255});
            buffer[offsets[bucket]++] = index;
        }
        order.swap(buffer);
    }
    return order;
}
#endif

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

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
