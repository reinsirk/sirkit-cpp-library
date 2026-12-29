// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Target_Sum_Subrectangles.cpp
// 参考（帯の累積和）: https://atcoder.jp/contests/abc410/editorial/13301?lang=ja
// 参考（乗算シフトによるハッシュ）: https://arxiv.org/pdf/1504.06804#page=7
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/target_sum_subrectangles.md
//
// API一覧
// count_subrectangles_with_sum(height,width,target,value_at): 合計がtargetの空でない長方形の個数(uint64_t)。
// value_at(row,col)は0始まりの同じ座標に同じint64_tの値を返す。帯の各列の和と累積和もint64_tに収める。
// 高さと幅は非負。空なら0。短い辺をS、長い辺をLとして、value_atがO(1)なら期待O(1+S^2 L)時間、
// 最悪O(1+S^2 L log(L+1))時間、追加領域O(1+L)。SIRKIT_DISABLE_SIMDでAVX2による高速化を無効にする。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_TARGET_SUM_SUBRECTANGLES_DEFINED
#define SIRKIT_TARGET_SUM_SUBRECTANGLES_DEFINED

namespace detail
{
inline std::int64_t AddSubrectanglePrefix(std::int64_t left, std::int64_t right)
{
#if !defined(SKIP_RUNTIME_CHECKS) && (defined(__GNUC__) || defined(__clang__))
    std::int64_t sum;
    if (__builtin_add_overflow(left, right, &sum))
    {
        throw std::overflow_error("count_subrectangles_with_sum: prefix overflow");
    }
#else
    const auto sum = static_cast<std::int64_t>(static_cast<std::uint64_t>(left) + static_cast<std::uint64_t>(right));
#ifndef SKIP_RUNTIME_CHECKS
    if (((left ^ sum) & (right ^ sum)) < 0)
    {
        throw std::overflow_error("count_subrectangles_with_sum: prefix overflow");
    }
#endif
#endif
    return sum;
}

inline std::uint64_t AddSubrectangleCount(std::uint64_t count, std::uint64_t matches)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (count > std::numeric_limits<std::uint64_t>::max() - matches)
    {
        throw std::overflow_error("count_subrectangles_with_sum: count overflow");
    }
#endif
    return count + matches;
}

struct SubrectangleBand
{
    std::span<std::int64_t> data;
    std::int64_t prefix = 0, low = 0, high = 0;

    void Append(std::size_t i, std::int64_t x)
    {
        prefix = AddSubrectanglePrefix(prefix, x);
        data[i + 1] = prefix;
        low = std::min(low, prefix);
        high = std::max(high, prefix);
    }
};

class SubrectanglePrefixCounts
{
    using Prefixes = std::span<const std::int64_t>;
    std::size_t slots_ = 0;
    std::unique_ptr<std::uint32_t[]> storage_;

    // 配列とハッシュ表で領域を共有する。各帯で初期化するのは先頭 size 個。
    std::uint32_t *Table(std::size_t size, std::size_t extra, std::uint32_t value)
    {
        const auto needed = size + extra;
        if (slots_ < needed)
        {
            storage_ = std::make_unique_for_overwrite<std::uint32_t[]>(needed);
            slots_ = needed;
        }
        std::fill_n(storage_.get(), size, value);
        return storage_.get();
    }

    static bool Wanted(std::int64_t x, std::int64_t target, std::int64_t &key)
    {
        // x と target の符号が異なり、差の符号が x から変われば範囲外。
        key = static_cast<std::int64_t>(static_cast<std::uint64_t>(x) - static_cast<std::uint64_t>(target));
        return ((x ^ target) & (x ^ key)) >= 0;
    }

    static std::uint64_t Ordered(Prefixes prefixes, std::int64_t target)
    {
        // 衝突が集中したら、(累積和, 位置) の順に並べて左端の候補を数え直す。
        using Entry = std::pair<std::int64_t, std::uint32_t>;
        std::vector<Entry> order;
        order.reserve(prefixes.size());
        for (std::uint32_t i = 0; i < prefixes.size(); ++i)
        {
            order.emplace_back(prefixes[i], i);
        }
        std::sort(order.begin(), order.end());
        std::uint64_t result = 0;
        // (x-target, i) も同じ順で増える。二つの境界は先に進めるだけでよい。
        auto first = order.begin(), last = first;
        for (const auto &[x, i] : order)
        {
            std::int64_t key;
            if (!Wanted(x, target, key))
            {
                continue;
            }
            while (first != order.end() && first->first < key)
            {
                ++first;
            }
            last = std::max(last, first);
            while (last != order.end() && *last < Entry{key, i})
            {
                ++last;
            }
            result += static_cast<std::uint64_t>(last - first);
        }
        return result;
    }

    // 乗算シフトの乗数をプロセスごとに一度だけ選ぶ。同じキーかどうかは元の値で判定する。
    static std::uint64_t Multiplier()
    {
        static const auto seed = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        static const std::uint64_t odd = std::mt19937_64(seed)() | 1;
        return odd;
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    // 狭義単調な部分には等しい値の組がない。直後と比べるため最後の1個を残す。
    __attribute__((target("avx2"))) static std::size_t StrictPrefix(Prefixes p, bool increasing)
    {
        std::size_t i = 0;
        for (; i + 5 <= p.size(); i += 4)
        {
            const auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p.data() + i));
            const auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(p.data() + i + 1));
            const auto cmp = increasing ? _mm256_cmpgt_epi64(b, a) : _mm256_cmpgt_epi64(a, b);
            if (_mm256_movemask_epi8(cmp) != -1)
            {
                break;
            }
        }
        return i;
    }
#endif

    static std::optional<std::uint64_t> Sorted(Prefixes prefixes, std::int64_t target, bool increasing)
    {
        std::uint64_t result = 0;
        // 和が 0 なら等しい累積和の組だけを数える。符号が逆なら、単調な帯には解がない。
        if (target == 0 || increasing != (target > 0))
        {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
            const bool supported = __builtin_cpu_supports("avx2");
            const bool use_avx2 = prefixes.size() > 64 && supported;
            if (use_avx2)
            {
                prefixes = prefixes.subspan(StrictPrefix(prefixes, increasing));
            }
#endif
            std::uint64_t run = 0;
            std::int64_t last = prefixes.front();
            for (auto x : prefixes.subspan(1))
            {
                if (increasing ? x < last : x > last)
                {
                    return std::nullopt;
                }
                run = last == x ? run + 1 : 0;
                result += run;
                last = x;
            }
            return target == 0 ? result : 0;
        }
        // 減少方向なら符号を反転する。INT64_MIN の絶対値も表せるよう符号なしで比較する。
        const auto norm = [&](std::int64_t x)
        {
            return increasing ? static_cast<std::uint64_t>(x) : -static_cast<std::uint64_t>(x);
        };
        std::size_t from = 0, to = 0;
        const auto d = norm(target);
        std::uint64_t prev = 0;
        for (auto x : prefixes.subspan(1))
        {
            const auto v = norm(x);
            if (v < prev)
            {
                return std::nullopt;
            }
            prev = v;
            if (v < d)
            {
                continue;
            }
            const auto y = v - d;
            // 現在値 v は y より大きいので、どちらの走査も遅くとも現在位置で止まる。
            while (norm(prefixes[from]) < y)
            {
                ++from;
            }
            to = std::max(from, to);
            while (norm(prefixes[to]) <= y)
            {
                ++to;
            }
            result += to - from;
        }
        return result;
    }

public:
    SubrectanglePrefixCounts() = default;
    SubrectanglePrefixCounts(const SubrectanglePrefixCounts &) = delete;

    std::uint64_t Count(const SubrectangleBand &input, std::int64_t target)
    {
        const Prefixes prefixes = input.data;
        const auto m = static_cast<std::uint64_t>(prefixes.size() - 1);
        const auto low = input.low, high = input.high;
        // 最小値と最大値がそれぞれ符号付き64ビットに収まっても、幅はその上限を超え得る。
        const auto magnitude = target < 0 ? -static_cast<std::uint64_t>(target) : static_cast<std::uint64_t>(target);
        const auto spread = static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low);
        if (magnitude > spread)
        {
            return 0;
        }
        if (spread == 0)
        {
            return m * (m + 1) / 2;
        }
        // 幅が小さければ、最小値からの差を配列の添字にする。短い帯では上限を緩める。
        if (spread <= std::max(m * 4, std::min<std::uint64_t>(m * 16, 16384)))
        {
            return Dense(prefixes, target, low, spread);
        }
        // 先頭と末尾に最小値と最大値があれば、単調性を確かめながら区間を数える。
        if ((low == 0 && high == prefixes.back()) || (high == 0 && low == prefixes.back()))
        {
            if (const auto sorted = Sorted(prefixes, target, low == 0))
            {
                return *sorted;
            }
        }
        return Sparse(prefixes, target);
    }

    std::uint64_t Sparse(Prefixes prefixes, std::int64_t target, std::uint64_t odd = Multiplier())
    {
        constexpr auto kNone = std::numeric_limits<std::uint32_t>::max();
        const auto n = prefixes.size();
        // 小さな表は余裕を持たせ、大きな表では初期化する領域を抑える。
        const auto base = std::bit_ceil(n - 1);
        const auto capacity = std::max(base, std::min<std::size_t>(base, 65536) * 4);
        // バケットの先頭、同じバケットの次の位置、出現回数を順に置く。キーは prefixes を参照する。
        auto *const buckets = Table(capacity, 2 * n, kNone);
        auto *const links = buckets + capacity;
        auto *const freq = links + n;
        const int shift = std::countl_zero(static_cast<std::uint64_t>(capacity - 1));
        // キーの比較回数に上限を設け、超えた帯だけソートで計算し直す。
        const auto limit = static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(std::bit_width(n));
        std::uint64_t probes = 0;
        const auto frequency = [&](std::int64_t x, std::uint32_t i, bool insert) -> std::uint32_t
        {
            const auto hash = static_cast<std::uint64_t>(x) * odd;
            auto &head = buckets[static_cast<std::size_t>(hash >> shift)];
            for (auto j = head; j != kNone; j = links[j])
            {
                ++probes;
                if (prefixes[j] == x)
                {
                    return insert ? freq[j]++ : freq[j];
                }
            }
            if (insert)
            {
                links[i] = head;
                freq[i] = 1;
                head = i;
            }
            return 0;
        };

        // target が 0 なら、頻度を増やす前の値を使えば検索は1回で済む。
        const auto collect = [&]<bool Zero>()
        {
            std::uint64_t result = 0;
            for (std::uint32_t i = 0; i < n; ++i)
            {
                if (probes > limit)
                {
                    return Ordered(prefixes, target);
                }
                if constexpr (Zero)
                {
                    result += frequency(prefixes[i], i, true);
                }
                else
                {
                    std::int64_t key;
                    if (Wanted(prefixes[i], target, key))
                    {
                        result += frequency(key, i, false);
                    }
                    frequency(prefixes[i], i, true);
                }
            }
            return result;
        };
        return target == 0 ? collect.template operator()<true>() : collect.template operator()<false>();
    }

private:
    std::uint64_t Dense(Prefixes prefixes, std::int64_t target, std::int64_t low, std::uint64_t spread)
    {
        auto *const buckets = Table(static_cast<std::size_t>(spread) + 1, 0, 0);
        std::uint64_t result = 0;
        if (target == 0)
        {
            for (const auto x : prefixes)
            {
                result += buckets[static_cast<std::size_t>(x - low)]++;
            }
        }
        else
        {
            for (const auto x : prefixes)
            {
                const auto index = static_cast<std::size_t>(x - low);
                const auto key = static_cast<std::uint64_t>(index) - static_cast<std::uint64_t>(target);
                if (key <= spread)
                {
                    result += buckets[static_cast<std::size_t>(key)];
                }
                ++buckets[index];
            }
        }
        return result;
    }
};
} // namespace detail

template <typename ValueAt>
[[nodiscard]] std::uint64_t count_subrectangles_with_sum(int height, int width, std::int64_t target, ValueAt value_at)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (height < 0 || width < 0)
    {
        throw std::invalid_argument("count_subrectangles_with_sum: negative dimension");
    }
#endif
    if (height == 0 || width == 0)
    {
        return 0;
    }
    const int rows = std::min(height, width);
    const int columns = std::max(height, width);
    const auto m = static_cast<std::size_t>(columns);
    // 1行なら列の和は不要。短すぎる帯や作業領域の大きい帯は1本ずつ処理する。
    const auto line_size = rows == 1 ? 0 : m;
    const bool pairs = rows > 1 && m >= 64 && m <= 65536;
    const auto extra_size = pairs ? m + 1 : 0;
    const auto buffer = std::make_unique_for_overwrite<std::int64_t[]>(line_size + m + 1 + extra_size);
    const std::span<std::int64_t> line(buffer.get(), line_size);
    const std::span<std::int64_t> prefixes(buffer.get() + line_size, m + 1);
    const std::span<std::int64_t> extra(buffer.get() + line_size + m + 1, extra_size);
    prefixes[0] = 0;
    if (pairs)
    {
        extra[0] = 0;
    }
    detail::SubrectanglePrefixCounts counts;
    const auto sweep = [&](auto read)
    {
        if (rows == 1)
        {
            detail::SubrectangleBand band{prefixes};
            for (int i = 0; i < columns; ++i)
            {
                band.Append(static_cast<std::size_t>(i), read(i, 0));
            }
            return counts.Count(band, target);
        }
        std::uint64_t answer = 0;
        for (int top = 0; top < rows; ++top)
        {
            std::ranges::fill(line, 0);
            // 連続する2本の帯をまとめると、列ごとの和の読み書きは1回で済む。
            const auto extend = [&]<bool Pair>(int bottom)
            {
                detail::SubrectangleBand first{prefixes}, second{extra};
                for (int i = 0; i < columns; ++i)
                {
                    const auto j = static_cast<std::size_t>(i);
                    auto x = detail::AddSubrectanglePrefix(line[j], read(i, bottom));
                    first.Append(j, x);
                    if constexpr (Pair)
                    {
                        x = detail::AddSubrectanglePrefix(x, read(i, bottom + 1));
                        second.Append(j, x);
                    }
                    line[j] = x;
                }
                // 帯内の区間数は最大 m*(m+1)/2 なので、検査は全体に足すときだけ行う。
                answer = detail::AddSubrectangleCount(answer, counts.Count(first, target));
                if constexpr (Pair)
                {
                    answer = detail::AddSubrectangleCount(answer, counts.Count(second, target));
                }
            };
            int bottom = top;
            if (pairs)
            {
                for (; bottom < rows - 1; bottom += 2)
                {
                    extend.template operator()<true>(bottom);
                }
            }
            for (; bottom < rows; ++bottom)
            {
                extend.template operator()<false>(bottom);
            }
        }
        return answer;
    };
    if (height > width)
    {
        return sweep([&](const int i, const int j) -> std::int64_t
                     {
                         return std::invoke(value_at, i, j);
                     });
    }
    return sweep([&](const int i, const int j) -> std::int64_t
                 {
                     return std::invoke(value_at, j, i);
                 });
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
