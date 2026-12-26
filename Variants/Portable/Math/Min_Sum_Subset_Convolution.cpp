// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Min_Sum_Subset_Convolution.cpp
// 参考（問題の定義と理論上界）: https://hexagonmath.org/2612.06592v1
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/min_sum_subset_convolution.md
//
// API一覧
// min_sum_subset_convolution(f,g): 各集合Sについて、UをSの部分集合とした f[U]+g[S^U] の最小値を返す。
// min_sum_subset_convolution_with_argmin(f,g): MinSumSubsetResult{values,argmin} を返す。
// values[S]は最小値、argmin[S]はそれを達成する最小のビットマスクU。空集合は0。
// f,gは同じ長さ2^nのint64_t列。負数も可。最小値がint64_tに収まらなければoverflow_error。
// 片方が定数なら畳み込みはO((n+1)*2^n)時間。
// min_sum_set_partition(cost): 長さ2^nのint64_t列。cost[S]はSを1組にする費用。cost[0]は無視。
// MinSumSetPartitionResult{cost,groups}: 全体の最小費用と各組のマスク列。空集合は0と空列。
// 分割では全体の最小費用がint64_tに収まらないときだけoverflow_error。負数も可。
// 3関数とも最悪O(3^n)時間、O(2^n)領域。
// x86の対応環境ではAVX2を利用。SIRKIT_DISABLE_SIMDで標準C++のみを使う。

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

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MIN_SUM_SUBSET_RESULT_DEFINED
#define SIRKIT_MIN_SUM_SUBSET_RESULT_DEFINED
struct MinSumSubsetResult
{
    std::vector<std::int64_t> values;
    std::vector<std::size_t> argmin;
};
#endif

#ifndef SIRKIT_DETAIL_MIN_SUM_SUBSET_DEFINED
#define SIRKIT_DETAIL_MIN_SUM_SUBSET_DEFINED
namespace detail
{
struct MinSumSubset
{
    using Table = std::span<const std::int64_t>;
    using Cost = std::int64_t;
    using Key = std::uint64_t;
    static constexpr Cost kMaximum = std::numeric_limits<Cost>::max();

    static bool add_overflow(Cost x, Cost y, Cost &sum)
    {
#if !defined(SIRKIT_FORCE_STANDARD_ARITHMETIC) && (defined(__GNUC__) || defined(__clang__))
        return __builtin_add_overflow(x, y, &sum);
#else
        // 符号が等しい2数を加えたとき、和の符号が変われば範囲外。
        sum = static_cast<Cost>(static_cast<Key>(x) + static_cast<Key>(y));
        return ((x ^ sum) & (y ^ sum)) < 0;
#endif
    }

    static void direct(Table f, Table g, MinSumSubsetResult &out)
    {
        for (std::size_t s = 0; s < f.size(); ++s)
        {
            Cost best = kMaximum;
            auto choice = f.size();
            for (auto a = s;; a = (a - 1) & s)
            {
                const auto x = f[a], y = g[s ^ a];
                Cost sum = 0;
                if (!add_overflow(x, y, sum))
                {
                    // 大きいマスクから試し、同額なら後の候補を残す。
                    if (sum <= best)
                    {
                        best = sum;
                        choice = a;
                    }
                }
                else if (y < 0)
                {
                    throw std::overflow_error("min-sum subset convolution: minimum too small");
                }
                if (a == 0)
                {
                    break;
                }
            }
            if (choice == f.size())
            {
                throw std::overflow_error("min-sum subset convolution: minimum too large");
            }
            out.values[s] = best;
            if (!out.argmin.empty())
            {
                out.argmin[s] = choice;
            }
        }
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    [[gnu::always_inline]]
#endif
    static inline void min_zeta(std::vector<Cost> &best)
    {
        for (std::size_t bit = 1; bit < best.size(); bit *= 2)
        {
            for (std::size_t base = 0; base < best.size(); base += 2 * bit)
            {
                for (auto i = base; i < base + bit; ++i)
                {
                    best[i + bit] = std::min(best[i + bit], best[i]);
                }
            }
        }
    }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    [[gnu::target("avx2")]] static void min_zeta_avx2(std::vector<Cost> &best)
    {
        min_zeta(best);
    }
#endif

    static void subset_minima(std::vector<Cost> &best, [[maybe_unused]] bool avx2)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if (avx2)
        {
            min_zeta_avx2(best);
            return;
        }
#endif
        min_zeta(best);
    }

    // 右マスクは左の補集合の部分集合。各左マスクに足せる最小値または最大値をまとめて調べる。
    // upperならビット反転で最大値を最小値に変える。出力表を作業領域として使う。
    static bool disjoint_overflow(Table f, Table g, Cost bound_f, Cost bound_g, bool upper, std::vector<Cost> &scratch, bool avx2)
    {
        Cost sum = 0;
        if (!add_overflow(bound_f, bound_g, sum))
        {
            return false;
        }
        for (std::size_t i = 0; i < g.size(); ++i)
        {
            scratch[i] = upper ? ~g[i] : g[i];
        }
        subset_minima(scratch, avx2);
        for (std::size_t i = 0; i < f.size(); ++i)
        {
            const auto z = scratch[(f.size() - 1) ^ i];
            if (add_overflow(f[i], upper ? ~z : z, sum) && (f[i] >= 0) == upper)
            {
                return true;
            }
        }
        return false;
    }

    // 片方が定数なら他方の部分集合最小値だけでよい。下位から順にビットを固定する。
    static void one_constant(Table table, Cost add, bool left_constant, MinSumSubsetResult &out, bool avx2)
    {
        auto &best = out.values;
        std::copy(table.begin(), table.end(), best.begin());
        auto &choice = out.argmin;
        if (choice.empty())
        {
            subset_minima(best, avx2);
        }
        else
        {
            for (std::size_t i = 0; i < choice.size(); ++i)
            {
                choice[i] = left_constant ? 0 : i;
            }
            for (std::size_t bit = 1; bit < best.size(); bit *= 2)
            {
                for (std::size_t base = 0; base < best.size(); base += 2 * bit)
                {
                    for (auto i = base; i < base + bit; ++i)
                    {
                        const auto j = i + bit;
                        // 同額なら左側に今回のビットがない方のマスクが小さい。
                        if (left_constant ? best[i] < best[j] : best[i] <= best[j])
                        {
                            best[j] = best[i];
                            choice[j] = choice[i] | (left_constant ? bit : 0);
                        }
                    }
                }
            }
        }
        for (auto &cost : best)
        {
            if (add_overflow(cost, add, cost))
            {
                throw std::overflow_error("min-sum subset convolution: minimum out of range");
            }
        }
    }

    static constexpr std::size_t kBlockSize = 512;
    template <class Word, std::size_t kLow = std::is_same_v<Word, Cost> ? 4 : 8>
    struct Kernel
    {
        // 下位2～3要素の行き先を3進数で列挙する。各桁が0なら左、1ならどちらにも入れず、2なら右。
        static constexpr std::size_t kCases = kLow == 4 ? 9 : 27;
        // 符号付き64ビット整数だけ、最上位ビットを反転して符号なしの順序と一致させる。
        static constexpr Key kBias = std::is_same_v<Word, Cost> ? Key{1} << 63 : Key{0};
        static constexpr std::size_t kColumns = kLow == 4 ? 9 : (sizeof(Word) == 2 ? 32 : 28);
        static constexpr auto kLeft = []
        {
            std::array<std::size_t, kCases> masks{};
            for (std::size_t i = 0; i < kCases; ++i)
            {
                for (std::size_t j = 1; j < kCases; j *= 3)
                {
                    masks[i] = masks[i] * 2 + (i / j % 3 == 0);
                }
            }
            return masks;
        }();

        static constexpr std::size_t kRows = kBlockSize / kLow;
        using Row = std::array<Word, kColumns>;
        using Block = std::array<Row, kRows>;
        using Arithmetic = std::conditional_t<std::is_same_v<Word, Cost>, Key, Word>;

        template <bool Clamp>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        [[gnu::always_inline]]
#endif
        static inline void combine(Block &best, const Row *left, const Row *right, std::size_t count)
        {
            for (std::size_t s = 0; s < count; ++s)
            {
                auto row = best[s];
                for (auto a = s;; a = (a - 1) & s)
                {
                    for (std::size_t j = 0; j < row.size(); ++j)
                    {
                        const auto x = static_cast<Arithmetic>(left[a][j]);
                        const auto y = static_cast<Arithmetic>(right[s ^ a][j]);
                        auto sum = static_cast<Word>(x + y);
                        if constexpr (Clamp)
                        {
                            // 非負同士の和で符号ビットが立ったら、全ビットを1にして符号ビットだけ戻す。
                            const auto overflow = ((x + y) & ~(x | y)) >> 63;
                            sum = static_cast<Cost>(((x + y) | (Key{0} - overflow)) ^ (overflow << 63));
                        }
                        row[j] = std::min(row[j], sum);
                    }
                    if (a == 0)
                    {
                        break;
                    }
                }
                best[s] = row;
            }
        }

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        template <bool Clamp>
        [[gnu::target("avx2")]] static void combine_avx2(Block &best, const Row *left, const Row *right, std::size_t count)
        {
            combine<Clamp>(best, left, right, count);
        }
#endif

        static std::array<Word, kLow> reduce(const Row &row)
        {
            std::array<Word, kLow> best{};
            best.fill(std::numeric_limits<Word>::max());
            for (std::size_t j = 0; j < kCases; ++j)
            {
                const auto low = kLeft[j] | kLeft[kCases - 1 - j];
                best[low] = std::min(best[low], row[j]);
            }
            return best;
        }

        // 左マスクの上位を小さい順に処理する。費用が下がったときだけその上位を記録する。
        // 最大値のままなら、初期値の0が最初の最適解。
        static void save_high(const Block &block, std::size_t count, std::size_t high, std::size_t a,
                              std::array<Word, kBlockSize> &saved, std::vector<std::size_t> &choice)
        {
            for (std::size_t i = 0; i < count; ++i)
            {
                const auto best = reduce(block[i]);
                for (std::size_t j = 0; j < kLow; ++j)
                {
                    const auto t = i * kLow + j;
                    if (best[j] < saved[t])
                    {
                        saved[t] = best[j];
                        choice[high * kBlockSize + t] = a * kBlockSize;
                    }
                }
            }
        }

        template <bool Left>
        static void pack(Table table, std::vector<Row> &dest, std::size_t offset, Cost origin, unsigned shift)
        {
            for (std::size_t i = 0; i < dest.size(); ++i)
            {
                std::array<Word, kLow> data{};
                for (std::size_t j = 0; j < kLow; ++j)
                {
                    const auto index = (i + offset) * kLow + j;
                    // 差を符号なしで求め、復元用の左の添字は下位ビットに置く。
                    const auto x = static_cast<Key>(table[index]) - static_cast<Key>(origin);
                    const auto key = (x << shift) | (Left && shift != 0 ? index : 0);
                    data[j] = static_cast<Word>(key ^ (Left ? kBias : 0));
                }
                for (std::size_t j = 0; j < kCases; ++j)
                {
                    dest[i][j] = data[kLeft[Left ? j : kCases - 1 - j]];
                }
            }
        }

        template <bool Stream = false>
        static void tiled(Table f, Table g, Cost min_f, Cost min_g, unsigned shift,
                          MinSumSubsetResult &out, bool square, [[maybe_unused]] bool avx2)
        {
            auto kernel = combine<false>;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
            if (avx2)
            {
                kernel = combine_avx2<false>;
            }
#endif
            // 最小値の和が範囲外でも、その2マスクを同時に選べないことがある。
            // 元の費用が64ビットに収まる差分の範囲だけを先に求める。
            Cost base = 0;
            const bool wraps = add_overflow(min_f, min_g, base);
            if (wraps && min_g > 0)
            {
                throw std::overflow_error("min-sum subset convolution: all sums too large");
            }
            const auto start = static_cast<Key>(base);
            const auto lower = wraps ? static_cast<Key>(std::numeric_limits<Cost>::min()) - start : Key{0};
            const auto upper = wraps ? std::numeric_limits<Key>::max() : static_cast<Key>(kMaximum) - start;
            const auto rows = f.size() / kLow;
            const auto count = std::min(kRows, rows);
            // 同じ表なら左は前半だけでよい。右は前半と後半で領域を使い回す。
            // 64ビットを超える幅では、左右とも使うブロックだけを毎回展開する。
            const auto capacity = Stream ? count : (square && rows > kRows ? rows / 2 : rows);
            std::vector<Row> left(capacity), right(capacity);
            if constexpr (!Stream)
            {
                pack<true>(f, left, 0, min_f, shift);
            }
            const bool recover = !out.argmin.empty() && shift == 0;
            for (std::size_t high = 0; high < rows / count; ++high)
            {
                if constexpr (!Stream)
                {
                    if (high == 0 || high * count == capacity)
                    {
                        pack<false>(g, right, high * count, min_g, shift);
                    }
                }
                Block block;
                for (std::size_t i = 0; i < count; ++i)
                {
                    block[i].fill(std::numeric_limits<Word>::max());
                }
                // 同じ表のとき、左右を入れ替えたうち左のマスクが小さい方を残す。
                const auto available = square ? high ^ std::bit_floor(high) : high;
                std::array<Word, kBlockSize> saved{};
                if (recover)
                {
                    saved.fill(std::numeric_limits<Word>::max());
                }
                for (std::size_t a = 0;; a = (a - available) & available)
                {
                    const auto b = (high ^ a) * count;
                    if constexpr (Stream)
                    {
                        pack<true>(f, left, a * count, min_f, shift);
                        pack<false>(g, right, b, min_g, shift);
                        auto process = kernel;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
                        // 上限を超え得るブロック対だけ、正方向のあふれを丸める。
                        const auto maximum = [count](Table table, std::size_t row)
                        {
                            const auto part = table.subspan(row * kLow, count * kLow);
                            return *std::max_element(part.begin(), part.end());
                        };
                        Cost sum = 0;
                        if (avx2 && add_overflow(maximum(f, a * count), maximum(g, b), sum))
                        {
                            process = combine_avx2<true>;
                        }
#endif
                        process(block, left.data(), right.data(), count);
                    }
                    else
                    {
                        kernel(block, left.data() + a * count, right.data() + (b & (capacity - 1)), count);
                    }
                    if (recover)
                    {
                        save_high(block, count, high, a, saved, out.argmin);
                    }
                    if (a == available)
                    {
                        break;
                    }
                }
                for (std::size_t i = 0; i < count; ++i)
                {
                    const auto best = reduce(block[i]);
                    for (std::size_t j = 0; j < kLow; ++j)
                    {
                        const auto index = (high * count + i) * kLow + j;
                        const auto key = static_cast<Key>(best[j]) ^ kBias;
                        const auto offset = key >> shift;
                        if (offset < lower || offset > upper)
                        {
                            throw std::overflow_error("min-sum subset convolution: minimum out of range");
                        }
                        out.values[index] = static_cast<Cost>(start + offset);
                        if (shift != 0)
                        {
                            out.argmin[index] = key & (f.size() - 1);
                        }
                    }
                }
            }
        }
    };

    static bool use_avx2()
    {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        return __builtin_cpu_supports("avx2");
#else
        return false;
#endif
    }

    // 各集合で、左右のどちらかを空にした2通りのうち少なくとも一方が上限未満か。
    static bool below_limit(Table f, Table g)
    {
        const auto below = [](Cost a, Cost b)
        {
            Cost sum = 0;
            return !add_overflow(a, b, sum) && sum < kMaximum;
        };
        for (std::size_t s = 0; s < f.size(); ++s)
        {
            if (!below(f[0], g[s]) && !below(f[s], g[0]))
            {
                return false;
            }
        }
        return true;
    }

    static void restore(Table f, Table g, MinSumSubsetResult &out)
    {
        for (std::size_t s = 0; s < out.argmin.size(); ++s)
        {
            const auto high = out.argmin[s], low = s & (kBlockSize - 1);
            auto a = high;
            // 正にあふれて負の最小値と同じビット列になった候補は使えない。
            Cost sum = 0;
            while (add_overflow(f[a], g[s ^ a], sum) || sum != out.values[s])
            {
                a = high | ((a - low) & low);
            }
            out.argmin[s] = a;
        }
    }

    static MinSumSubsetResult solve(Table f, Table g, bool trace, bool avx2)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (f.size() != g.size() || !std::has_single_bit(f.size()))
        {
            throw std::invalid_argument("min-sum subset convolution: size must be the same power of two");
        }
#endif
        MinSumSubsetResult out;
        out.values.resize(f.size());
        if (trace)
        {
            out.argmin.resize(f.size());
        }
        // 小さい表では3進数への展開を省く。
        if (f.size() < kBlockSize / 4)
        {
            direct(f, g, out);
            return out;
        }
        const auto bounds = [](Table table)
        {
            auto lo = table[0], hi = table[0];
            for (const auto x : table)
            {
                lo = std::min(lo, x);
                hi = std::max(hi, x);
            }
            return std::pair{lo, hi};
        };
        const bool square = f.data() == g.data() || std::equal(f.begin(), f.end(), g.begin());
        const auto [lo_f, hi_f] = bounds(f);
        const auto [lo_g, hi_g] = square ? std::pair{lo_f, hi_f} : bounds(g);
        const auto range_f = static_cast<Key>(hi_f) - static_cast<Key>(lo_f);
        const auto range_g = static_cast<Key>(hi_g) - static_cast<Key>(lo_g);
        const auto width = range_f + range_g;
        if (range_f == 0 && range_g == 0)
        {
            Cost min_sum = 0;
            if (add_overflow(lo_f, lo_g, min_sum))
            {
                throw std::overflow_error("min-sum subset convolution: sum out of range");
            }
            std::fill(out.values.begin(), out.values.end(), min_sum);
        }
        else if (range_f == 0)
        {
            one_constant(g, lo_f, true, out, avx2);
        }
        else if (range_g == 0)
        {
            one_constant(f, lo_g, false, out, avx2);
        }
        else if (width < range_f)
        {
            // 負方向へあふれた候補が1つでもあれば、その和を含む集合の最小値は表せない。
            if (disjoint_overflow(f, g, lo_f, lo_g, false, out.values, avx2))
            {
                throw std::overflow_error("min-sum subset convolution: minimum too small");
            }
            // 正方向のあふれは、全ての最小値が上限未満なら上限に丸められる。
            // それ以外と標準C++版では、実際にあふれる組があるときだけ直接列挙する。
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
            const bool clamp = avx2 && below_limit(f, g);
#else
            constexpr bool clamp = false;
#endif
            if (!clamp && disjoint_overflow(f, g, hi_f, hi_g, true, out.values, avx2))
            {
                direct(f, g, out);
                return out;
            }
            // 基準をINT64_MINにすると、差分の最上位ビットを反転した比較値は元の費用になる。
            constexpr auto origin = std::numeric_limits<Cost>::min();
            Kernel<Cost>::tiled<true>(f, g, origin, 0, 0, out, square, avx2);
            restore(f, g, out);
        }
        else
        {
            // 左マスクも含めた比較値の上限が 2^53 未満なら、binary64 で全候補を厳密に加算・比較できる。
            // binary64 以外の環境では 64 ビット整数を使う。
            constexpr bool binary64 = std::numeric_limits<double>::is_iec559 &&
                                      std::numeric_limits<double>::radix == 2 &&
                                      std::numeric_limits<double>::digits == 53 && sizeof(double) == 8;
            constexpr Key exact_limit = binary64 ? (Key{1} << 53) - 1 : 0;
            const auto shift = trace ? static_cast<unsigned>(std::countr_zero(f.size())) : 0U;
            if (width <= (static_cast<Key>(std::numeric_limits<std::uint16_t>::max()) >> shift))
            {
                Kernel<std::uint16_t>::tiled(f, g, lo_f, lo_g, shift, out, square, avx2);
            }
            else if (width <= (static_cast<Key>(std::numeric_limits<std::uint32_t>::max()) >> shift))
            {
                Kernel<std::uint32_t>::tiled(f, g, lo_f, lo_g, shift, out, square, avx2);
            }
            else if (width <= (exact_limit >> shift))
            {
                // 展開後の表が半分で済む場合だけ、下位3要素をまとめて並列度を上げる。
                if (square && f.size() > kBlockSize)
                {
                    Kernel<double>::tiled(f, g, lo_f, lo_g, shift, out, square, avx2);
                }
                else
                {
                    Kernel<double, 4>::tiled(f, g, lo_f, lo_g, shift, out, square, avx2);
                }
            }
            else if (width <= (std::numeric_limits<Key>::max() >> shift))
            {
                Kernel<Cost>::tiled(f, g, lo_f, lo_g, shift, out, square, avx2);
            }
            else
            {
                // 費用とマスクを一緒に格納できない。先に最適な上位を求め、下位9ビットだけを復元する。
                Kernel<Cost>::tiled(f, g, lo_f, lo_g, 0, out, square, avx2);
                restore(f, g, out);
            }
        }
        return out;
    }
};
}
#endif

#ifndef SIRKIT_MIN_SUM_SUBSET_CONVOLUTION_DEFINED
#define SIRKIT_MIN_SUM_SUBSET_CONVOLUTION_DEFINED
inline std::vector<std::int64_t> min_sum_subset_convolution(std::span<const std::int64_t> f, std::span<const std::int64_t> g)
{
    return detail::MinSumSubset::solve(f, g, false, detail::MinSumSubset::use_avx2()).values;
}
#endif

#ifndef SIRKIT_MIN_SUM_SUBSET_CONVOLUTION_WITH_ARGMIN_DEFINED
#define SIRKIT_MIN_SUM_SUBSET_CONVOLUTION_WITH_ARGMIN_DEFINED
inline MinSumSubsetResult min_sum_subset_convolution_with_argmin(std::span<const std::int64_t> f, std::span<const std::int64_t> g)
{
    return detail::MinSumSubset::solve(f, g, true, detail::MinSumSubset::use_avx2());
}
#endif

#ifndef SIRKIT_MIN_SUM_SET_PARTITION_RESULT_DEFINED
#define SIRKIT_MIN_SUM_SET_PARTITION_RESULT_DEFINED
struct MinSumSetPartitionResult
{
    std::int64_t cost;
    std::vector<std::size_t> groups;
};
#endif

#ifndef SIRKIT_DETAIL_MIN_SUM_SET_PARTITION_DEFINED
#define SIRKIT_DETAIL_MIN_SUM_SET_PARTITION_DEFINED
namespace detail
{
struct MinSumSetPartition
{
    using Cost = std::int64_t;
    using Table = std::span<const Cost>;
    using Low = std::uint64_t;
    // 上位を符号付きにして、2語を辞書順で比較する。加える項は高々n個。
    using Wide = std::pair<Cost, Low>;

    static Wide add(Wide x, Cost y)
    {
        const auto low = x.second + static_cast<Low>(y);
        return {x.first - (y < 0) + (low < x.second), low};
    }

    static Wide add(Cost x, Cost y)
    {
        return add({-static_cast<Cost>(x < 0), static_cast<Low>(x)}, y);
    }

    // 最上位要素の組を除いた残りを列挙。戻り値は最小費用と残りのマスク。
    template <class T>
    static std::pair<Wide, std::size_t> split(Table cost, const std::vector<T> &dp, std::size_t s)
    {
        auto best = add(dp[0], cost[s]);
        std::size_t rest = 0;
        const auto lower = s ^ std::bit_floor(s);
        for (auto a = lower; a != 0; a = (a - 1) & lower)
        {
            const auto value = add(dp[a], cost[s ^ a]);
            if (value < best)
            {
                best = value;
                rest = a;
            }
        }
        return {best, rest};
    }

    template <class T>
    static MinSumSetPartitionResult restore(Table cost, const std::vector<T> &dp)
    {
        auto s = cost.size() - 1;
        auto [total, rest] = split(cost, dp, s);
        // 全体を1組にできるため、最小費用が上限を超えることはない。
        if (total < Wide{-1, Low{1} << 63})
        {
            throw std::overflow_error("min-sum set partition: minimum too small");
        }
        MinSumSetPartitionResult result{static_cast<Cost>(total.second), {s ^ rest}};
        while (rest != 0)
        {
            s = rest;
            rest = split(cost, dp, s).second;
            result.groups.push_back(s ^ rest);
        }
        return result;
    }

    static MinSumSetPartitionResult solve(Table cost)
    {
        if (cost.size() == 1)
        {
            return {0, {}};
        }
        // 最後の1段は全体集合の答えだけ必要。最上位要素のない前半だけを保持する。
        std::vector<Cost> dp(cost.size() / 2);
        try
        {
            for (std::size_t bit = 1; bit < dp.size(); bit *= 2)
            {
                const auto next = min_sum_subset_convolution(Table(dp).first(bit), cost.subspan(bit, bit));
                std::copy(next.begin(), next.end(), dp.begin() + bit);
            }
        }
        catch (const std::overflow_error &)
        {
            // 部分集合で下限を割っても残りの費用で戻ることがある。2語で計算し直す。
            std::vector<Wide> wide(dp.size());
            for (std::size_t s = 1; s < wide.size(); ++s)
            {
                wide[s] = split(cost, wide, s).first;
            }
            return restore(cost, wide);
        }
        return restore(cost, dp);
    }
};
}
#endif

#ifndef SIRKIT_MIN_SUM_SET_PARTITION_DEFINED
#define SIRKIT_MIN_SUM_SET_PARTITION_DEFINED
inline MinSumSetPartitionResult min_sum_set_partition(std::span<const std::int64_t> cost)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!std::has_single_bit(cost.size()))
    {
        throw std::invalid_argument("min-sum set partition: size must be a power of two");
    }
#endif
    return detail::MinSumSetPartition::solve(cost);
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
