#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 5c1ecaba9f2b8dcc0a1a72a4e3e0962c5a94ce6470715db6726818b134f42d21
// Verify: https://atcoder.jp/contests/abc107/tasks/arc101_b
// Submission: https://atcoder.jp/contests/abc107/submissions/81728816

// Library: Algorithm/Subarray_Median_Order.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（中央値判定の±1累積和）: https://img.atcoder.jp/arc101/editorial.pdf
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/subarray_median_order.md
//
// API一覧
// SubarrayMedianSide::upper/lower: 偶数長で大きい側/小さい側の中央値。upperが既定。
// count_subarray_medians_at_least(a,x,side): x以上の中央値を持つ非空連続部分列数。O(n+1)時間・領域。
// kth_subarray_median(a,k,side): 連続部分列の中央値を昇順に並べた1始まりk番目。範囲外はnullopt。
// 順位はO((n+1)log(n+2))時間、単調列でO(n+1)時間、O(n+1)領域。部分列は位置で区別。
// count_subarray_medians_at_least(a,x,l,r,side) / kth_subarray_median(a,k,l,r,side):
// 長さがl以上r以下に限る。1..nとの共通部分を対象にする。計算量は上と同じ。
// aは長さnをO(1)で取得できる多重走査可能な範囲。n<=UINT32_MAX。要素の順序比較とコピーはO(1)とする。
// SIRKIT_DISABLE_SIMDでAVX2による高速化を無効化。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <type_traits>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SUBARRAY_MEDIAN_ORDER_DEFINED
#define SIRKIT_SUBARRAY_MEDIAN_ORDER_DEFINED

enum class SubarrayMedianSide
{
    upper,
    lower,
};

namespace detail
{
template <class Sequence>
concept SubarrayMedianRange =
    std::ranges::forward_range<const Sequence> && std::ranges::sized_range<const Sequence> &&
    std::totally_ordered<std::ranges::range_value_t<const Sequence>>;

inline std::size_t SubarrayMedianStorage(auto n, std::size_t maximum)
{
    if (n > std::numeric_limits<std::uint32_t>::max() || maximum == 0 || n > (maximum - 1) / 2)
    {
        throw std::length_error("subarray median: input too long");
    }
    return static_cast<std::size_t>(n) * 2 + 1;
}
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
// 8歩で増やす各頻度(visits)と、手前の累積和の各頻度を何倍するかを持つ。
// areaは8歩内の答えへの寄与、endは8歩後の条件を満たす個数への寄与。
// localとtailは同じ8歩内に始まる区間についての対応する値。
struct MedianSteps
{
    std::int8_t visits[8]{}, area[8]{}, end[8]{};
    std::int8_t offset{}, shift{}, local{}, tail{};
};

inline constexpr auto kMedianSteps = []
{
    std::array<MedianSteps, 256> table{};
    for (int mask = 0; mask < 256; ++mask)
    {
        auto &row = table[mask];
        int b = 0;
        for (int i = 0; i < 8; ++i)
        {
            row.offset = std::min<int>(row.offset, b);
            b += 1 - 2 * ((mask >> i) & 1);
        }
        row.shift = b;
        b = -row.offset;
        for (int i = 0; i < 8; ++i)
        {
            const int down = (mask >> i) & 1;
            const int direction = 1 - 2 * down;
            ++row.visits[b];
            const int q = b + 1 - down;
            // 過去の頻度への係数と、ここまでに登録した頻度からの増分に分ける。
            int delta = 1;
            if (q < 8)
            {
                row.area[q] += direction * (8 - i);
                row.end[q] += direction;
                delta += direction * row.visits[q];
            }
            row.local += delta * (8 - i);
            row.tail += delta;
            b += direction;
        }
    }
    return table;
}();

template <std::integral Value>
[[gnu::target("avx2")]]
inline int MedianStepMask(const Value *a, Value x)
{
    // 符号なしの順序は最上位ビットを反転すると符号付きの順序になる。
    using Signed = std::make_signed_t<Value>;
    constexpr Signed kBias = std::is_unsigned_v<Value> ? std::numeric_limits<Signed>::min() : 0;
    const auto threshold = static_cast<Signed>(x) ^ kBias;
    const auto first = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(a));
    if constexpr (sizeof(Value) == 4)
    {
        const auto values = _mm256_xor_si256(first, _mm256_set1_epi32(kBias));
        const auto mask = _mm256_cmpgt_epi32(_mm256_set1_epi32(threshold), values);
        return _mm256_movemask_ps(_mm256_castsi256_ps(mask));
    }
    else
    {
        const auto second = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(a + 4));
        const auto bias = _mm256_set1_epi64x(kBias);
        const auto limit = _mm256_set1_epi64x(threshold);
        const auto low = _mm256_cmpgt_epi64(limit, _mm256_xor_si256(first, bias));
        const auto high = _mm256_cmpgt_epi64(limit, _mm256_xor_si256(second, bias));
        return _mm256_movemask_pd(_mm256_castsi256_pd(low)) | (_mm256_movemask_pd(_mm256_castsi256_pd(high)) << 4);
    }
}

template <std::integral Value>
[[gnu::target("avx2")]]
inline std::uint64_t MedianFullAvx2(const Value *a, int n, Value x, bool lower, std::uint32_t *frequency)
{
    std::uint64_t answer = 0;
    auto parts = _mm256_setzero_si256();
    auto *f = frequency + n;
    const int invert = lower ? 255 : 0;
    int left = n;
    constexpr int kBatch = 2048;
    auto *lo = f, *hi = f;
    // 先頭で同じ方向に連続する部分では各高さをちょうど1回通る。
    const auto first = MedianStepMask(a, x) ^ invert;
    if (first == 0 || first == 255)
    {
        int run = 8;
        while (n - run >= 8 && (MedianStepMask(a + run, x) ^ invert) == first)
        {
            run += 8;
        }
        if (run == n)
        {
            return (first == 0) != lower ? std::uint64_t(n) * (n + 1U) / 2 : 0;
        }
        a += run;
        left -= run;
        if (first == 0)
        {
            // 上向きにrun歩進むと条件を満たす個数が毎回1増える。
            // 残りの右端でもこの分を数えるので、nからn-run+1までの和を加える。
            hi += run;
            f += run;
            answer = std::uint64_t(run) * (2 * n + 1 - run) / 2;
        }
        else
        {
            lo -= run - 1;
            ++hi;
            f -= run;
        }
        std::fill(lo, hi, 1);
    }
    // これから到達し得る範囲だけを初期化する。[lo,hi) 内は初期化済み。
    for (;;)
    {
        const int todo = std::min(left, kBatch);
        if (f - todo < lo)
        {
            std::fill(f - todo, lo, 0);
            lo = f - todo;
        }
        if (f + todo >= hi)
        {
            std::fill(hi, f + todo + 1, 0);
            hi = f + todo + 1;
        }
        const int stop = left - todo;
        for (; left - stop >= 8; a += 8)
        {
            left -= 8;
            const auto mask = MedianStepMask(a, x) ^ invert;
            const auto &step = kMedianSteps[mask];
            // 8歩全て上向きのときだけ、最後に右隣の9個目を参照する。
            if (!mask)
            {
                answer += std::uint64_t(left + 1) * f[8];
            }
            auto *base = f + step.offset;
            f += step.shift;
            const auto counters = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(base));
            const auto times = _mm256_cvtepi8_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(step.visits)));
            const auto area = _mm256_cvtepi8_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(step.area)));
            const auto end = _mm256_cvtepi8_epi32(_mm_loadl_epi64(reinterpret_cast<const __m128i *>(step.end)));
            // 個数の増減は後続の全ての右端にも寄与する。64ビット加算の途中で
            // 負の項や桁あふれがあっても、最終値は2^64未満に収まる。
            const auto multiplier = _mm256_add_epi32(area, _mm256_sign_epi32(_mm256_set1_epi32(left), end));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(base), _mm256_add_epi32(counters, times));
            const auto even = _mm256_mul_epi32(counters, multiplier);
            const auto odd = _mm256_mul_epi32(_mm256_srli_epi64(counters, 32), _mm256_srli_epi64(multiplier, 32));
            parts = _mm256_add_epi64(parts, _mm256_add_epi64(even, odd));
            answer += step.local + std::uint64_t(left) * step.tail;
        }
        if (stop == 0)
        {
            break;
        }
    }
    alignas(32) std::uint64_t sums[4];
    _mm256_store_si256(reinterpret_cast<__m256i *>(sums), parts);
    answer += sums[0] + sums[1] + sums[2] + sums[3];
    for (; left; --left, ++a)
    {
        const int down = (*a < x) != lower;
        ++*f;
        const std::uint64_t crossed = f[1 - down];
        answer += std::uint64_t(left) * (down ? 1 - crossed : 1 + crossed);
        f += 1 - 2 * down;
    }
    // 下側は符号を反転した和が非負の区間を、総数から引く。
    return lower ? std::uint64_t(n) * (n + 1U) / 2 - answer : answer;
}
#endif

template <SubarrayMedianRange Sequence>
struct MedianSearch
{
    using Value = std::ranges::range_value_t<const Sequence>;
    const Sequence &values;
    std::unique_ptr<std::uint32_t[]> frequency;
    std::size_t capacity, n, low, high;
    bool upper;

    MedianSearch(const Sequence &input, std::size_t l, std::size_t r, SubarrayMedianSide side)
        : values(input), capacity(SubarrayMedianStorage(std::ranges::size(values), std::vector<std::uint32_t>().max_size())), n(capacity / 2),
          low(std::max<std::size_t>(1, l)), high(std::min(n, r)), upper(side == SubarrayMedianSide::upper)
    {
    }

    std::uint64_t total() const
    {
        return low > high ? 0 : (high - low + 1) * (std::uint64_t{2} * n + 2 - low - high) / 2;
    }

    // 長さを固定できる場合は、区間内のしきい値以上の要素数だけで判定する。
    std::uint64_t fixed_length(const Value &x) const
    {
        auto first = std::ranges::begin(values);
        auto it = first;
        const auto end = std::ranges::end(values);
        const auto needed = low / 2 + std::size_t(!upper || low % 2 != 0);
        std::size_t above = 0;
        for (std::size_t i = 0; i < low; ++i)
        {
            above += !(*it++ < x);
        }
        std::uint64_t result = above >= needed;
        for (; it != end; ++it)
        {
            above -= !(*first++ < x);
            above += !(*it < x);
            result += above >= needed;
        }
        return result;
    }

    std::uint64_t band(const Value &x)
    {
        // 右端rを進めるとき、追加する左端r-lowと除く左端r-high-1の
        // 累積和を、右端と別のイテレータで追いかける。
        auto add = std::ranges::begin(values);
        auto remove = add;
        std::size_t b = n, first = n, last = n;
        std::size_t r = 0, count = 0;
        std::uint64_t answer = 0;
        for (const auto &value : values)
        {
            const std::size_t down = value < x;
            const std::size_t crossed = frequency[b + upper - down];
            count = down ? count - crossed : count + crossed;
            b = b + 1 - 2 * down;
            if (++r < low)
            {
                continue;
            }
            ++frequency[last];
            count += last < b + upper;
            if (r > high)
            {
                --frequency[first];
                count -= first < b + upper;
                first = first + 1 - 2 * (*remove++ < x);
            }
            answer += count;
            last = last + 1 - 2 * (*add++ < x);
        }
        return answer;
    }

    std::uint64_t count(const Value &threshold)
    {
        if (low > high)
        {
            return 0;
        }
        if (low == high)
        {
            return fixed_length(threshold);
        }
        if (!frequency)
        {
            frequency = std::make_unique_for_overwrite<std::uint32_t[]>(capacity);
        }
        if (low != 1 || high != n)
        {
            std::fill_n(frequency.get(), capacity, 0);
            return band(threshold);
        }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
        if constexpr (std::ranges::contiguous_range<const Sequence> && std::integral<Value> &&
                      (sizeof(Value) == 4 || sizeof(Value) == 8) &&
                      !std::is_volatile_v<std::remove_reference_t<std::ranges::range_reference_t<const Sequence>>>)
        {
            const bool can_use_avx2 = __builtin_cpu_supports("avx2");
            if (use_avx2(n, can_use_avx2))
            {
                return MedianFullAvx2(std::ranges::data(values), static_cast<int>(n), threshold, !upper, frequency.get());
            }
        }
#endif
        std::fill_n(frequency.get(), capacity, 0);
        auto balance = n;
        // 各要素の処理前に1回ずつ登録し、最後の累積和は登録しない。頻度は最大n。
        const auto scan = [&](auto inclusive)
        {
            std::size_t count = 0;
            std::uint64_t answer = 0;
            // 連続した整数列では16個が同じ側なら、比較結果を共有する。
            // 両側が混ざったら次のまとまりは通常の走査で処理し、再判定の負担を抑える。
            auto it = std::ranges::begin(values);
            const auto end = std::ranges::end(values);
            const auto advance = [&](std::size_t down)
            {
                ++frequency[balance];
                count += inclusive;
                const std::size_t crossed = frequency[balance + inclusive - down];
                count = down ? count - crossed : count + crossed;
                balance = balance + 1 - 2 * down;
                answer += count;
            };
            if constexpr (std::ranges::contiguous_range<const Sequence> &&
                          std::integral<std::ranges::range_value_t<const Sequence>>)
            {
                auto remaining = n;
                while (remaining >= 16)
                {
                    unsigned below = 0;
                    for (int i = 0; i < 16; ++i)
                    {
                        below += it[i] < threshold;
                    }
                    if (below == 0)
                    {
                        for (int i = 0; i < 16; ++i)
                        {
                            advance(0);
                        }
                    }
                    else if (below == 16)
                    {
                        for (int i = 0; i < 16; ++i)
                        {
                            advance(1);
                        }
                    }
                    else
                    {
                        const auto length = std::min<std::size_t>(remaining, 256);
                        for (std::size_t i = 0; i < length; ++i)
                        {
                            advance(it[i] < threshold);
                        }
                        remaining -= length;
                        it += length;
                        continue;
                    }
                    remaining -= 16;
                    it += 16;
                }
            }
            for (; it != end; ++it)
            {
                advance(*it < threshold);
            }
            return answer;
        };
        return upper ? scan(std::true_type{}) : scan(std::false_type{});
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    static bool use_avx2(std::size_t size, bool supported)
    {
        // 8歩分の係数を加えても符号付き32ビットに収める。
        return size >= 64 && size <= std::numeric_limits<std::int32_t>::max() / 2 && supported;
    }
#endif

    std::size_t sorted_rank(std::uint64_t rank) const
    {
        // 各長さ2d(+1)で、先頭p個のどれかが中央値の位置になる区間は
        // max(0, min(a-2d, b-d)) 個。dの範囲で三角数の差を取る。
        const auto count_positions = [](std::uint64_t a, std::uint64_t b, std::uint64_t from, std::uint64_t to)
        {
            const auto triangle = [](std::uint64_t x, std::uint64_t y)
            {
                const auto t = x - std::min(x, y);
                return t * (t + 1) / 2;
            };
            const auto limit = a - b + 1;
            return triangle(b, from) - triangle(b, to) - (triangle(to, limit) - triangle(from, limit));
        };
        std::size_t left = 0, right = n;
        while (left + 1 < right)
        {
            const auto p = left + (right - left) / 2;
            const auto odd = count_positions(n, p, low / 2, (high + 1) / 2);
            const auto even = count_positions(n + 1, p + !upper, (low + 1) / 2, high / 2 + 1);
            if (rank <= odd + even)
            {
                right = p;
            }
            else
            {
                left = p;
            }
        }
        return left;
    }

    // 標本だけで分けても候補がほとんど減らないときは、各9個のうち
    // 3個ずつの中央値を取り、その3個の中央値を代表にする。
    static Value choose(std::vector<Value> &candidates, std::size_t size, bool grouped)
    {
        if (!grouped)
        {
            const auto step = (size - 1) / 8;
            std::array<Value, 9> sample{candidates[0], candidates[step], candidates[2 * step], candidates[3 * step], candidates[4 * step], candidates[5 * step], candidates[6 * step], candidates[7 * step], candidates[size - 1]};
            std::sort(sample.begin(), sample.end());
            return sample[4];
        }
        const auto begin = candidates.begin();
        for (int level = 0; level < 2; ++level)
        {
            size /= 3;
            for (std::size_t i = 0; i < size; ++i)
            {
                auto group = begin + 3 * i;
                std::sort(group, group + 3);
                std::iter_swap(begin + i, group + 1);
            }
        }
        std::sort(begin, begin + size);
        return candidates[size / 2];
    }

    template <class Indexed>
    std::optional<Value> sorted(const Indexed &seq, std::uint64_t rank) const
    {
        if (std::ranges::is_sorted(seq))
        {
            return std::ranges::begin(seq)[sorted_rank(rank)];
        }
        if (std::ranges::is_sorted(seq, std::greater<>{}))
        {
            return std::ranges::begin(seq)[n - 1 - sorted_rank(rank)];
        }
        return std::nullopt;
    }

    std::optional<Value> select(std::uint64_t rank)
    {
        const std::uint64_t entries = total();
        if (rank == 0 || rank > entries)
        {
            return std::nullopt;
        }
        if (low == 1)
        {
            // 長さ1を含むとき、列の最小値と最大値は必ず答えの候補になる。
            if (rank == 1)
            {
                return *std::ranges::min_element(values, std::less<>{});
            }
            if (rank == entries)
            {
                return *std::ranges::max_element(values, std::less<>{});
            }
        }
        std::vector<Value> candidates;
        if constexpr (std::ranges::contiguous_range<const Sequence>)
        {
            if (auto value = sorted(values, rank))
            {
                return value;
            }
            const auto ptr = std::ranges::data(values);
            candidates = std::vector<Value>(ptr, ptr + n);
        }
        else
        {
            candidates.reserve(n);
            for (const auto &v : values)
            {
                candidates.push_back(v);
            }
            if (auto value = sorted(candidates, rank))
            {
                return value;
            }
        }
        const auto wanted = entries - rank + 1;
        std::optional<Value> answer;
        std::size_t size = n;
        const auto retain = [&](auto test) -> std::size_t
        {
            if constexpr (std::is_arithmetic_v<Value>)
            {
                // 算術型のコピーは安い。比較結果で書き込み位置だけを進める。
                std::size_t keep = 0;
                for (std::size_t i = 0; i < size; ++i)
                {
                    candidates[keep] = candidates[i];
                    keep += test(candidates[i]);
                }
                return keep;
            }
            else
            {
                auto begin = candidates.begin();
                return std::partition(begin, begin + size, test) - begin;
            }
        };
        bool grouped = false;
        while (size > 16)
        {
            const Value pivot = choose(candidates, size, grouped);
            std::size_t keep = 0;
            if (count(pivot) >= wanted)
            {
                answer.emplace(pivot);
                keep = retain([&](const Value &x)
                              {
                                  return pivot < x;
                              });
            }
            else
            {
                keep = retain([&](const Value &x)
                              {
                                  return x < pivot;
                              });
            }
            grouped = keep > size - size / 8;
            size = keep;
        }
        std::sort(candidates.begin(), candidates.begin() + size);
        std::size_t l = 0;
        while (l < size)
        {
            const auto mid = l + (size - l) / 2;
            if (count(candidates[mid]) >= wanted)
            {
                answer.emplace(candidates[mid]);
                l = mid + 1;
            }
            else
            {
                size = mid;
            }
        }
        return answer;
    }
};
} // namespace detail

template <detail::SubarrayMedianRange Sequence>
[[nodiscard]] std::uint64_t count_subarray_medians_at_least(
    const Sequence &values, const std::ranges::range_value_t<const Sequence> &threshold,
    std::size_t min_length, std::size_t max_length, SubarrayMedianSide side = SubarrayMedianSide::upper)
{
    return detail::MedianSearch<Sequence>(values, min_length, max_length, side).count(threshold);
}

template <detail::SubarrayMedianRange Sequence>
[[nodiscard]] std::uint64_t count_subarray_medians_at_least(
    const Sequence &values, const std::ranges::range_value_t<const Sequence> &threshold,
    SubarrayMedianSide side = SubarrayMedianSide::upper)
{
    return detail::MedianSearch<Sequence>(values, 1, std::numeric_limits<std::size_t>::max(), side).count(threshold);
}

template <detail::SubarrayMedianRange Sequence>
[[nodiscard]] std::optional<std::ranges::range_value_t<const Sequence>> kth_subarray_median(
    const Sequence &values, std::uint64_t rank, std::size_t min_length, std::size_t max_length,
    SubarrayMedianSide side = SubarrayMedianSide::upper)
{
    return detail::MedianSearch<Sequence>(values, min_length, max_length, side).select(rank);
}

template <detail::SubarrayMedianRange Sequence>
[[nodiscard]] std::optional<std::ranges::range_value_t<const Sequence>> kth_subarray_median(
    const Sequence &values, std::uint64_t rank, SubarrayMedianSide side = SubarrayMedianSide::upper)
{
    return detail::MedianSearch<Sequence>(values, 1, std::numeric_limits<std::size_t>::max(), side).select(rank);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <cstdint>
#include <vector>

int main()
{
    std::uint64_t n{};
    verify_in >> n;
    std::vector<int> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    const auto count = n * (n + 1) / 2;
    verify_out << *sirkit::kth_subarray_median(values, count / 2 + 1) << '\n';
}
