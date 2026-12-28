#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 4363c35ace21b4588a77a7f53ca56fc43710d630cada88af089a139c8b10e923
// Verify: https://atcoder.jp/contests/abc324/tasks/abc324_g
// Submission: https://atcoder.jp/contests/abc324/submissions/81728790

// Library: DataStructure/Orthogonal_Range_Index.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（直交範囲の分割）: https://atcoder.jp/contests/abc324/editorial/7422
// 参考（距離による絞り込み）: https://atcoder.jp/contests/abc233/editorial/3168
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/orthogonal_range_index.md
//
// API一覧
// OrthogonalRangeIndex(points={}): 平面上の点を静的に索引化する。Pointはint64_tの組(x,y)。重複も1点ずつ数える。
// size(), empty(): 点数、空であるか。各O(1)。n点はINT_MAX個以下。コピーは独立しムーブ元は空。
// Box{x_min,x_max,y_min,y_max}: 各軸で下限と上限を含む。省略時は全範囲。下限が上限を超えたら空。
// count(box): 長方形内の点の個数。kth_x(box,k): x昇順、同じxでは入力順でk番目の入力添字。
// kth_linf_distance(center,k): 全点を中心からのチェビシェフ距離で並べたときのk番目の距離(uint64_t)。
// kと添字は0始まり。該当する点がなければnullopt。各照会は固定長整数でO(log(n+2))時間。
// 構築とコピーはO(1+n log(n+1))時間、O(n+1)ワード。距離の二分探索は高々64回。
//
// [同梱のウェーブレット行列]
// [WaveletMatrix<T=int64_t>]
// bool以外の64bit以下の整数列。符号付きの最小値/最大値も扱う。区間は半開・順位kは0始まり。
// WaveletMatrix()/WaveletMatrix(values): 空/列を構築。vectorとspanを受け取る。
// build(values): 独立した列へ再構築。失敗時は元の列を維持。clear()/swap(): 空にする/交換する。
// size()/empty(): 要素数/空ならtrue、O(1)。コピーは独立。move元は空になる。
// access(i)/operator[](i): i番目の値。count(l,r,x)/rank(x,l,r): xの個数。
// count_less(l,r,x)/count_less_equal(l,r,x): x未満/x以下の個数。
// range_freq(l,r,lower,upper): lower<=value<upperの個数。lower>=upperなら0。
// kth_smallest(l,r,k)/kth_largest(l,r,k): 昇順/降順k番目。0<=k<r-lが前提。
// KthQuery{left,right,k}/RankQuery{left,right,value}: 半開区間での0始まりの順位/指定値の照会。
// kth_smallest_batch(queries)/rank_batch(queries): 各照会の答えを同じ順で返す。照会列はconst span。
// q件でO(1+q(1+B))時間、出力を除きO(1)追加領域。空の照会列も可。
// range_min(l,r)/range_max(l,r): 非空区間の最小/最大。
// predecessor(l,r,x)/successor(l,r,x): x未満の最大/x以上の最小。なければnullopt。
// Bは値の順序符号を最小値で平行移動した最大値のbit幅（0..64）。構築O(n(1+B))。
// 値域が広く種類の少ない列では、内部で座標圧縮して段数を減らす。
// 格納はO(1+B*ceil(n/64))語、構築中は追加O(n)。照会はO(1+B)。n<=UINT32_MAX。
// SKIP_RUNTIME_CHECKSで添字/区間/順位の検査を除く。件数の表現上限は常に確認する。
// accessの先頭と末尾は保存した値を返す。値域の両端が同じ上位ビットを持つ間は1区間だけを追う。
// rankは標準SWAR経路と、GCC/Clang x86のCPU対応を確認したPOPCNT経路を持つ。
// 32/64bit型の構築はn>=128で対応CPUのAVX2を使う。小さい列・他の整数型は標準経路。
// 64bitのGCC/Clang x86でBMI2とPOPCNTを使える場合、rankにBZHIとPOPCNTを使う。
// コンパイル対象が既にPOPCNT/AVX2を要求する場合、追加のCPU判定を省く。
// SIRKIT_DISABLE_SIMDで追加のCPU判定・POPCNT専用経路・AVX2実装を除く。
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
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif
#include <concepts>
#include <numeric>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WAVELET_POPCOUNT_DEFINED
#define SIRKIT_WAVELET_POPCOUNT_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline unsigned wavelet_software_popcount(std::uint64_t value) noexcept
{
    value -= (value >> 1) & UINT64_C(0x5555555555555555);
    value = (value & UINT64_C(0x3333333333333333)) + ((value >> 2) & UINT64_C(0x3333333333333333));
    value = (value + (value >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
    return static_cast<unsigned>((value * UINT64_C(0x0101010101010101)) >> 56);
}
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__)) && !defined(__POPCNT__)
inline const bool wavelet_has_popcnt = []
{
    __builtin_cpu_init();
    return static_cast<bool>(__builtin_cpu_supports("popcnt"));
}();
#if defined(__x86_64__)
inline unsigned wavelet_hardware_popcount(std::uint64_t value) noexcept
{
    std::uint64_t result;
    __asm__("popcnt{ %1, %0| %0, %1}" : "=r"(result) : "r"(value) : "cc");
    return static_cast<unsigned>(result);
}
#else
__attribute__((target("popcnt"))) inline unsigned wavelet_hardware_popcount(std::uint64_t value) noexcept
{
    return static_cast<unsigned>(std::popcount(value));
}
#endif
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#if !defined(__AVX2__)
inline const bool wavelet_has_avx2 = []
{
    __builtin_cpu_init();
    return static_cast<bool>(__builtin_cpu_supports("avx2"));
}();
#endif
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
inline constexpr bool wavelet_use_bzhi(bool bmi2, bool popcnt) noexcept
{
    return bmi2 && popcnt;
}
inline const bool wavelet_has_bzhi = []
{
    __builtin_cpu_init();
    return wavelet_use_bzhi(__builtin_cpu_supports("bmi2"), __builtin_cpu_supports("popcnt"));
}();
inline unsigned wavelet_prefix_bzhi(std::uint64_t x, std::uint64_t offset) noexcept
{
    std::uint64_t n;
    __asm__("bzhi{ %2, %1, %0| %0, %1, %2}\n\tpopcnt %0, %0" : "=r"(n) : "r"(x), "r"(offset) : "cc");
    return static_cast<unsigned>(n);
}
#endif
inline unsigned wavelet_popcount(std::uint64_t value) noexcept
{
#if defined(__POPCNT__) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE)
    return static_cast<unsigned>(std::popcount(value));
#elif !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    return wavelet_has_popcnt ? wavelet_hardware_popcount(value) : wavelet_software_popcount(value);
#else
    return wavelet_software_popcount(value);
#endif
}
}
#endif

#ifndef SIRKIT_WAVELET_RANK_BITS_DEFINED
#define SIRKIT_WAVELET_RANK_BITS_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
class WaveletRankBits
{
    std::vector<std::uint64_t> words_;
    std::vector<std::uint32_t> prefix_;

public:
    // end == n が64の倍数でも、マスクを掛ける語を読めるようにする。
    explicit WaveletRankBits(std::size_t count)
        : words_(count / 64 + 1)
    {
    }
    void set(std::size_t index) noexcept
    {
        words_[index >> 6] |= std::uint64_t{1} << (index & 63);
    }
    void finish()
    {
        prefix_.resize(words_.size());
        std::uint32_t ones = 0;
        for (std::size_t i = 0; i < words_.size(); ++i)
        {
            prefix_[i] = ones;
            ones += wavelet_popcount(words_[i]);
        }
    }
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    template <class U>
    __attribute__((target("avx2")))
    std::size_t
    build_avx2(std::span<const U> values, unsigned shift)
    {
        prefix_.resize(words_.size());
        std::uint32_t ones = 0;
        for (std::size_t word = 0; word < words_.size(); ++word)
        {
            const auto start = word * 64;
            const auto count = std::min(std::size_t{64}, values.size() - start);
            std::uint64_t packed = 0;
            std::size_t i = 0;
            if constexpr (sizeof(U) == 4)
            {
                const auto shifts = _mm256_set1_epi32(static_cast<int>(31 - shift));
                for (; i + 8 <= count; i += 8)
                {
                    const auto loaded = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values.data() + start + i));
                    const auto shifted = _mm256_sllv_epi32(loaded, shifts);
                    packed |= static_cast<std::uint64_t>(_mm256_movemask_ps(_mm256_castsi256_ps(shifted))) << i;
                }
            }
            else if constexpr (sizeof(U) == 8)
            {
                const auto shifts = _mm256_set1_epi64x(static_cast<std::int64_t>(63 - shift));
                for (; i + 4 <= count; i += 4)
                {
                    const auto loaded = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values.data() + start + i));
                    const auto shifted = _mm256_sllv_epi64(loaded, shifts);
                    packed |= static_cast<std::uint64_t>(_mm256_movemask_pd(_mm256_castsi256_pd(shifted))) << i;
                }
            }
            for (; i < count; ++i)
            {
                packed |= static_cast<std::uint64_t>((values[start + i] >> shift) & U{1}) << i;
            }
            words_[word] = packed;
            prefix_[word] = ones;
            ones += wavelet_popcount(packed);
        }
        return values.size() - ones;
    }
#endif
    template <class U>
    std::size_t build_bits(std::span<const U> values, unsigned shift)
    {
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if constexpr (sizeof(U) == 4 || sizeof(U) == 8)
        {
#if defined(__AVX2__)
            if (values.size() >= 128)
            {
                return build_avx2(values, shift);
            }
#else
            if (values.size() >= 128 && wavelet_has_avx2)
            {
                return build_avx2(values, shift);
            }
#endif
        }
#endif
        prefix_.resize(words_.size());
        std::uint32_t ones = 0;
        for (std::size_t word = 0; word < words_.size(); ++word)
        {
            const auto start = word * 64;
            const auto count = std::min(std::size_t{64}, values.size() - start);
            std::uint64_t packed = 0;
            for (std::size_t i = 0; i < count; ++i)
            {
                packed |= static_cast<std::uint64_t>((values[start + i] >> shift) & U{1}) << i;
            }
            words_[word] = packed;
            prefix_[word] = ones;
            ones += wavelet_popcount(packed);
        }
        return values.size() - ones;
    }
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
    template <class U>
    __attribute__((target("avx2"))) void partition_avx2(std::span<const U> values, std::size_t zeros, std::span<U> output) const
    {
        constexpr unsigned lanes = 32 / sizeof(U);
        static constexpr auto permutation = []
        {
            std::array<std::array<std::array<std::int32_t, 8>, 2>, 1u << lanes> table{};
            for (unsigned mask = 0; mask < (1u << lanes); ++mask)
            {
                for (unsigned group = 0; group < 2; ++group)
                {
                    unsigned position = 0;
                    for (unsigned i = 0; i < lanes; ++i)
                    {
                        if (((mask >> i) & 1u) == group)
                        {
                            for (unsigned part = 0; part < sizeof(U) / 4; ++part)
                            {
                                table[mask][group][position++] = static_cast<std::int32_t>(i * (sizeof(U) / 4) + part);
                            }
                        }
                    }
                }
            }
            return table;
        }();
        static constexpr auto masks = []
        {
            std::array<std::array<std::int32_t, 8>, lanes + 1> table{};
            for (unsigned count = 0; count <= lanes; ++count)
            {
                for (unsigned i = 0; i < count * (sizeof(U) / 4); ++i)
                {
                    table[count][i] = -1;
                }
            }
            return table;
        }();
        static constexpr auto counts = []
        {
            std::array<unsigned char, 1u << lanes> table{};
            for (unsigned mask = 0; mask < (1u << lanes); ++mask)
            {
                unsigned count = 0;
                for (unsigned i = 0; i < lanes; ++i)
                {
                    count += (mask >> i) & 1u;
                }
                table[mask] = static_cast<unsigned char>(count);
            }
            return table;
        }();
        std::size_t low = 0, high = zeros, i = 0;
        // 両側に1ベクトル分の未使用領域がある間は、不要な末尾も上書きしてよい。
        for (; low + lanes <= zeros && high + lanes <= values.size(); i += lanes)
        {
            const auto packed = static_cast<unsigned>((words_[i >> 6] >> (i & 63)) & ((1u << lanes) - 1));
            const auto ones = static_cast<unsigned>(counts[packed]), zero_count = lanes - ones;
            const auto value = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values.data() + i));
            const auto zero_order = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(permutation[packed][0].data()));
            const auto one_order = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(permutation[packed][1].data()));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(output.data() + low), _mm256_permutevar8x32_epi32(value, zero_order));
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(output.data() + high), _mm256_permutevar8x32_epi32(value, one_order));
            low += zero_count;
            high += ones;
        }
        for (; i + lanes <= values.size(); i += lanes)
        {
            const auto packed = static_cast<unsigned>((words_[i >> 6] >> (i & 63)) & ((1u << lanes) - 1));
            const auto ones = static_cast<unsigned>(counts[packed]), zero_count = lanes - ones;
            const auto value = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(values.data() + i));
            const auto zero_order = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(permutation[packed][0].data()));
            const auto one_order = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(permutation[packed][1].data()));
            const auto zero_mask = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(masks[zero_count].data()));
            const auto one_mask = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(masks[ones].data()));
            if constexpr (sizeof(U) == 4)
            {
                _mm256_maskstore_epi32(reinterpret_cast<std::int32_t *>(output.data() + low), zero_mask,
                                       _mm256_permutevar8x32_epi32(value, zero_order));
                _mm256_maskstore_epi32(reinterpret_cast<std::int32_t *>(output.data() + high), one_mask,
                                       _mm256_permutevar8x32_epi32(value, one_order));
            }
            else
            {
                // 組込関数が要求する64bitのABI型を使う。
                using StoreWord = decltype(_mm256_extract_epi64(__m256i{}, 0));
                _mm256_maskstore_epi64(reinterpret_cast<StoreWord *>(output.data() + low), zero_mask,
                                       _mm256_permutevar8x32_epi32(value, zero_order));
                _mm256_maskstore_epi64(reinterpret_cast<StoreWord *>(output.data() + high), one_mask,
                                       _mm256_permutevar8x32_epi32(value, one_order));
            }
            low += zero_count;
            high += ones;
        }
        for (; i < values.size(); ++i)
        {
            const auto bit = static_cast<std::size_t>((words_[i >> 6] >> (i & 63)) & 1);
            output[bit ? high++ : low++] = values[i];
        }
    }
#endif
    template <class U>
    void partition(std::span<const U> values, unsigned shift,
                   std::size_t zeros, std::span<U> output) const
    {
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if constexpr (sizeof(U) == 4 || sizeof(U) == 8)
        {
#if defined(__AVX2__)
            if (values.size() >= 128)
            {
                partition_avx2(values, zeros, output);
                return;
            }
#else
            if (values.size() >= 128 && wavelet_has_avx2)
            {
                partition_avx2(values, zeros, output);
                return;
            }
#endif
        }
#endif
        std::size_t low = 0, high = zeros;
        for (U value : values)
        {
            const auto bit = static_cast<std::size_t>((value >> shift) & U{1});
            output[bit ? high : low] = value;
            low += bit ^ std::size_t{1};
            high += bit;
        }
    }
    bool at(std::size_t index) const noexcept
    {
        return (words_[index >> 6] >> (index & 63)) & 1;
    }
    std::size_t rank1(std::size_t end) const noexcept
    {
#if !defined(SIRKIT_DISABLE_SIMD) && !defined(SIRKIT_WAVELET_FORCE_SOFTWARE) && (defined(__GNUC__) || defined(__clang__)) && defined(__x86_64__)
        if (wavelet_has_bzhi)
        {
            return prefix_[end >> 6] + wavelet_prefix_bzhi(words_[end >> 6], end & 63);
        }
#endif
        const auto mask = (std::uint64_t{1} << (end & 63)) - 1;
        return prefix_[end >> 6] + wavelet_popcount(words_[end >> 6] & mask);
    }
};
}
#endif

#ifndef SIRKIT_WAVELET_MATRIX_DEFINED
#define SIRKIT_WAVELET_MATRIX_DEFINED
namespace detail
{
inline void CheckWaveletMatrixSize(std::size_t size)
{
    if (size > std::numeric_limits<std::uint32_t>::max())
    {
        throw std::length_error("WaveletMatrix count limit");
    }
}
}

template <class T = std::int64_t>
class WaveletMatrix
{
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) <= sizeof(std::uint64_t));
    static_assert(std::is_same_v<T, std::remove_cv_t<T>>);
    using U = std::make_unsigned_t<T>;
    static constexpr unsigned digits = std::numeric_limits<U>::digits;
    static constexpr U sign = std::is_signed_v<T> ? static_cast<U>(U{1} << (digits - 1)) : U{0};
    static U ordered(T value) noexcept
    {
        return static_cast<U>(value) ^ sign;
    }
    static T restore(U code) noexcept
    {
        return std::bit_cast<T>(static_cast<U>(code ^ sign));
    }

    std::size_t n_ = 0;
    unsigned bits_ = 0;
    U base_ = 0, maximum_ = 0;
    T first_ = 0, last_ = 0;
    std::vector</*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WaveletRankBits> levels_;
    std::vector<std::size_t> zero_;
    std::vector<U> keys_;

    U encode(U key) const noexcept
    {
        if (keys_.empty())
        {
            return static_cast<U>(key - base_);
        }
        return static_cast<U>(std::lower_bound(keys_.begin(), keys_.end(), key) - keys_.begin());
    }
    T decode(U code) const noexcept
    {
        return restore(keys_.empty() ? static_cast<U>(base_ + code) : keys_[code]);
    }

    void check_range(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > n_)
        {
            throw std::out_of_range("WaveletMatrix range");
        }
#else
        static_cast<void>(left);
        static_cast<void>(right);
#endif
    }
    // 安定分割の出力用配列を一時的な辞書に使う。0は空、登録済みならID+1。衝突が続いたら通常の構築へ戻る。
    template <class Work>
    bool compress(std::span<const T> values, std::vector<Work> &current, std::vector<Work> &scratch)
    {
        const auto slots = std::bit_floor(std::min(n_, std::size_t{16384}));
        const auto limit = std::min(n_ / 64, slots / 16);
        const auto shift = 64 - (std::bit_width(slots) - 1);
        std::vector<U> keys;
        std::size_t collisions = 0;
        // 片端に種類が偏る場合に備えて、両端から交互に読む。IDは元の位置に書く。
        constexpr std::size_t chunk = 256;
        const auto chunks = (n_ - 1) / chunk + 1;
        for (std::size_t j = 0; j < chunks; ++j)
        {
            const auto first = (j % 2 == 0 ? j / 2 : chunks - 1 - j / 2) * chunk;
            const auto last = first + std::min(chunk, n_ - first);
            for (std::size_t i = first; i < last; ++i)
            {
                const U key = ordered(values[i]);
                auto slot = static_cast<std::size_t>((std::uint64_t{key} * UINT64_C(0x9e3779b97f4a7c15)) >> shift);
                unsigned probes = 0;
                while (scratch[slot] != 0 && keys[scratch[slot] - 1] != key)
                {
                    if (++probes == 8 || ++collisions > n_ / 16)
                    {
                        return false;
                    }
                    slot = (slot + 1) & (slots - 1);
                }
                if (scratch[slot] == 0)
                {
                    if (keys.size() == limit)
                    {
                        return false;
                    }
                    keys.push_back(key);
                    scratch[slot] = static_cast<Work>(keys.size());
                }
                current[i] = scratch[slot] - 1;
            }
        }
        // 出現順のIDを昇順の順位に変換する。照会には整列した値だけを残す。
        keys_ = keys;
        std::sort(keys_.begin(), keys_.end());
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            scratch[i] = static_cast<Work>(encode(keys[i]));
        }
        for (auto &x : current)
        {
            x = scratch[x];
        }
        bits_ = static_cast<unsigned>(std::bit_width(keys.size() - 1));
        return true;
    }
    template <class Work>
    void build_levels(std::span<const T> values)
    {
        std::vector<Work> current(n_), next(n_);
        if (bits_ < 16 || n_ < 4096 || !compress(values, current, next))
        {
            for (std::size_t i = 0; i < n_; ++i)
            {
                current[i] = static_cast<Work>(ordered(values[i]) - base_);
            }
        }
        levels_.reserve(bits_);
        zero_.reserve(bits_);
        for (unsigned depth = 0; depth < bits_; ++depth)
        {
            const unsigned shift = bits_ - 1 - depth;
            levels_.emplace_back(n_);
            auto &bits = levels_.back();
            const auto zeros = bits.build_bits(std::span<const Work>(current), shift);
            zero_.push_back(zeros);
            // 最下段では次の段に渡す列を作らない。
            if (shift == 0)
            {
                break;
            }
            bits.partition(std::span<const Work>(current), shift, zeros, std::span<Work>(next));
            current.swap(next);
        }
    }
    void initialize(std::span<const T> values)
    {
        detail::CheckWaveletMatrixSize(values.size());
        n_ = values.size();
        if (n_ == 0)
        {
            return;
        }
        first_ = values.front();
        last_ = values.back();
        base_ = maximum_ = ordered(values[0]);
        for (T value : values)
        {
            const auto key = ordered(value);
            base_ = std::min(base_, key);
            maximum_ = std::max(maximum_, key);
        }
        bits_ = static_cast<unsigned>(std::bit_width(static_cast<U>(maximum_ - base_)));
        if (bits_ == 0)
        {
            return;
        }
        if constexpr (sizeof(U) > sizeof(std::uint32_t))
        {
            if (bits_ <= 32)
            {
                build_levels<std::uint32_t>(values);
                return;
            }
        }
        build_levels<U>(values);
    }
    template <bool StopWhenEmpty>
    std::size_t rank_code(U code, std::size_t left, std::size_t right) const noexcept
    {
        for (unsigned depth = 0; depth < bits_; ++depth)
        {
            const auto a = levels_[depth].rank1(left), b = levels_[depth].rank1(right);
            const bool one = ((code >> (bits_ - 1 - depth)) & U{1}) != 0;
            left = one ? zero_[depth] + a : left - a;
            right = one ? zero_[depth] + b : right - b;
            if constexpr (StopWhenEmpty)
            {
                if (left == right)
                {
                    return 0;
                }
            }
        }
        return right - left;
    }
    std::size_t count_less_unchecked(std::size_t left, std::size_t right, U value) const noexcept
    {
        if (left == right || value <= base_)
        {
            return 0;
        }
        if (value > maximum_)
        {
            return right - left;
        }
        const U code = encode(value);
        std::size_t result = 0;
        for (unsigned depth = 0; depth < bits_; ++depth)
        {
            const auto ones_left = levels_[depth].rank1(left), ones_right = levels_[depth].rank1(right);
            const auto zeros_left = left - ones_left, zeros_right = right - ones_right;
            const bool one = ((code >> (bits_ - 1 - depth)) & U{1}) != 0;
            result += one ? zeros_right - zeros_left : 0;
            left = one ? zero_[depth] + ones_left : zeros_left;
            right = one ? zero_[depth] + ones_right : zeros_right;
        }
        return result;
    }

public:
    struct KthQuery
    {
        std::size_t left, right, k;
    };
    struct RankQuery
    {
        std::size_t left, right;
        T value;
    };

    WaveletMatrix() = default;
    explicit WaveletMatrix(std::span<const T> values)
    {
        initialize(values);
    }
    explicit WaveletMatrix(const std::vector<T> &values)
        : WaveletMatrix(std::span<const T>(values))
    {
    }
    WaveletMatrix(const WaveletMatrix &) = default;
    WaveletMatrix &operator=(const WaveletMatrix &other)
    {
        if (this != &other)
        {
            WaveletMatrix next(other);
            swap(next);
        }
        return *this;
    }
    WaveletMatrix(WaveletMatrix &&other) noexcept
        : n_(std::exchange(other.n_, 0)), bits_(std::exchange(other.bits_, 0)),
          base_(std::exchange(other.base_, U{0})), maximum_(std::exchange(other.maximum_, U{0})),
          first_(other.first_), last_(other.last_),
          levels_(std::move(other.levels_)), zero_(std::move(other.zero_)), keys_(std::move(other.keys_))
    {
    }
    WaveletMatrix &operator=(WaveletMatrix &&other) noexcept
    {
        if (this != &other)
        {
            WaveletMatrix temporary(std::move(other));
            swap(temporary);
        }
        return *this;
    }
    void swap(WaveletMatrix &other) noexcept
    {
        std::swap(n_, other.n_);
        std::swap(bits_, other.bits_);
        std::swap(base_, other.base_);
        std::swap(maximum_, other.maximum_);
        std::swap(first_, other.first_);
        std::swap(last_, other.last_);
        levels_.swap(other.levels_);
        zero_.swap(other.zero_);
        keys_.swap(other.keys_);
    }
    friend void swap(WaveletMatrix &a, WaveletMatrix &b) noexcept
    {
        a.swap(b);
    }
    void build(std::span<const T> values)
    {
        WaveletMatrix next(values);
        swap(next);
    }
    void build(const std::vector<T> &values)
    {
        build(std::span<const T>(values));
    }
    void clear() noexcept
    {
        WaveletMatrix next;
        swap(next);
    }
    std::size_t size() const noexcept
    {
        return n_;
    }
    bool empty() const noexcept
    {
        return n_ == 0;
    }
    T access(std::size_t index) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (index >= n_)
        {
            throw std::out_of_range("WaveletMatrix index");
        }
#endif
        if (index == 0)
        {
            return first_;
        }
        if (index == n_ - 1)
        {
            return last_;
        }
        U code = 0;
        for (unsigned depth = 0; depth < bits_; ++depth)
        {
            const auto bit = static_cast<std::size_t>(levels_[depth].at(index));
            const auto ones = levels_[depth].rank1(index);
            code = static_cast<U>((code << 1) | bit);
            const auto zeros = index - ones;
            index = zeros ^ (((zero_[depth] + ones) ^ zeros) & (std::size_t{0} - bit));
        }
        return decode(code);
    }
    T operator[](std::size_t index) const
    {
        return access(index);
    }
    std::size_t rank(T value, std::size_t left, std::size_t right) const
    {
        check_range(left, right);
        const U key = ordered(value);
        if (left == right || key < base_ || key > maximum_)
        {
            return 0;
        }
        if (bits_ == 0)
        {
            return right - left;
        }
        const U code = encode(key);
        if (!keys_.empty() && keys_[code] != key)
        {
            return 0;
        }
        if (bits_ == 1)
        {
            const auto ones = levels_[0].rank1(right) - levels_[0].rank1(left);
            return code == 0 ? (right - left) - ones : ones;
        }
        // 幅や列が小さい場合は、各段の早期終了判定を省く。
        return bits_ <= 8 || n_ <= 128 ? rank_code<false>(code, left, right) : rank_code<true>(code, left, right);
    }
    std::size_t count(std::size_t left, std::size_t right, T value) const
    {
        return rank(value, left, right);
    }
    std::size_t count_less(std::size_t left, std::size_t right, T value) const
    {
        check_range(left, right);
        return count_less_unchecked(left, right, ordered(value));
    }
    std::size_t count_less_equal(std::size_t left, std::size_t right, T value) const
    {
        check_range(left, right);
        const U key = ordered(value);
        return key == std::numeric_limits<U>::max() ? right - left : count_less_unchecked(left, right, static_cast<U>(key + U{1}));
    }
    std::size_t range_freq(std::size_t left, std::size_t right, T lower, T upper) const
    {
        check_range(left, right);
        if (lower >= upper || left == right)
        {
            return 0;
        }
        const U lo = ordered(lower), hi = ordered(upper);
        if (bits_ <= 1)
        {
            const bool first = lo <= base_ && base_ < hi;
            const bool last = lo <= maximum_ && maximum_ < hi;
            if (first == last)
            {
                return first ? right - left : 0;
            }
            const auto ones = levels_[0].rank1(right) - levels_[0].rank1(left);
            return last ? ones : (right - left) - ones;
        }
        if (lo <= base_)
        {
            return count_less_unchecked(left, right, hi);
        }
        if (hi > maximum_)
        {
            return right - left - count_less_unchecked(left, right, lo);
        }
        const U begin = encode(lo), end = encode(hi);
        if (begin == end)
        {
            return 0;
        }
        if (end - begin == 1)
        {
            return rank_code<true>(begin, left, right);
        }

        // 2つの境界の上位ビットが一致する間は、ひとつの区間だけを追う。
        const unsigned common = bits_ - static_cast<unsigned>(std::bit_width(static_cast<U>(begin ^ end)));
        for (unsigned d = 0; d < common; ++d)
        {
            const auto a = levels_[d].rank1(left), b = levels_[d].rank1(right);
            const bool one = (begin >> (bits_ - 1 - d)) & U{1};
            left = one ? zero_[d] + a : left - a;
            right = one ? zero_[d] + b : right - b;
        }
        // 分岐後は2本の降下を同時に進める。上側と下側で加えた個数の差を取る。
        std::size_t left2 = left, right2 = right, below = 0, above = 0;
        for (unsigned d = common; d < bits_; ++d)
        {
            const auto a = levels_[d].rank1(left), b = levels_[d].rank1(right);
            const auto c = levels_[d].rank1(left2), e = levels_[d].rank1(right2);
            const auto shift = bits_ - 1 - d;
            const bool one = (begin >> shift) & U{1};
            const bool two = (end >> shift) & U{1};
            below += one ? (right - b) - (left - a) : 0;
            above += two ? (right2 - e) - (left2 - c) : 0;
            left = one ? zero_[d] + a : left - a;
            right = one ? zero_[d] + b : right - b;
            left2 = two ? zero_[d] + c : left2 - c;
            right2 = two ? zero_[d] + e : right2 - e;
        }
        return above - below;
    }
    T kth_smallest(std::size_t left, std::size_t right, std::size_t k) const
    {
        check_range(left, right);
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= right - left)
        {
            throw std::out_of_range("WaveletMatrix rank");
        }
#endif
        U code = 0;
        for (unsigned depth = 0; depth < bits_; ++depth)
        {
            const auto a = levels_[depth].rank1(left), b = levels_[depth].rank1(right);
            const auto low = left - a, high = right - b;
            const auto zeros = high - low;
            const bool one = k >= zeros;
            code = static_cast<U>((code << 1) | static_cast<unsigned>(one));
            const auto mask = std::size_t{0} - static_cast<std::size_t>(one); // 1側なら全ビットを立てる。
            k -= mask & zeros;
            left = low ^ ((low ^ (zero_[depth] + a)) & mask);
            right = high ^ ((high ^ (zero_[depth] + b)) & mask);
        }
        return decode(code);
    }

private:
    template <bool Select>
    auto batch(std::span<const std::conditional_t<Select, KthQuery, RankQuery>> queries) const
    {
        using Answer = std::conditional_t<Select, T, std::size_t>;
        std::vector<Answer> out(queries.size());
        if (queries.size() < 8 || bits_ <= 1 || (!Select && !keys_.empty()))
        {
            for (std::size_t i = 0; i < queries.size(); ++i)
            {
                const auto &q = queries[i];
                if constexpr (Select)
                {
                    out[i] = kth_smallest(q.left, q.right, q.k);
                }
                else
                {
                    out[i] = rank(q.value, q.left, q.right);
                }
            }
            return out;
        }
        // 依存するのは同じ照会のひとつ上の段だけ。小さな組に分けて段ごとに進める。
        constexpr std::size_t block = 384;
        struct Cursor
        {
            std::uint32_t left, right, k;
            U code;
        };
        std::array<Cursor, block> cursors;
        for (std::size_t start = 0; start < queries.size();)
        {
            const auto length = std::min(block, queries.size() - start);
            for (std::size_t j = 0; j < length; ++j)
            {
                const auto &q = queries[start + j];
                check_range(q.left, q.right);
                auto &c = cursors[j];
                c = {static_cast<std::uint32_t>(q.left), static_cast<std::uint32_t>(q.right), 0, 0};
                if constexpr (Select)
                {
#ifndef SKIP_RUNTIME_CHECKS
                    if (q.k >= q.right - q.left)
                    {
                        throw std::out_of_range("WaveletMatrix rank");
                    }
#endif
                    c.k = static_cast<std::uint32_t>(q.k);
                }
                else
                {
                    const U value = ordered(q.value);
                    if (value < base_ || value > maximum_)
                    {
                        c.right = c.left;
                    }
                    else
                    {
                        c.code = static_cast<U>(value - base_);
                    }
                }
            }
            for (unsigned d = 0; d < bits_; ++d)
            {
                const auto zero = static_cast<std::uint32_t>(zero_[d]);
                const auto &bits = levels_[d];
                for (std::size_t j = 0; j < length; ++j)
                {
                    auto &c = cursors[j];
                    const auto a = static_cast<std::uint32_t>(bits.rank1(c.left));
                    const auto b = static_cast<std::uint32_t>(bits.rank1(c.right));
                    const auto low = c.left - a, high = c.right - b;
                    bool take;
                    if constexpr (Select)
                    {
                        const auto zeros = high - low;
                        take = c.k >= zeros;
                        c.code = static_cast<U>((c.code << 1) | static_cast<unsigned>(take));
                        c.k -= zeros & (0u - static_cast<std::uint32_t>(take));
                    }
                    else
                    {
                        take = (c.code >> (bits_ - 1 - d)) & U{1};
                    }
                    const auto mask = 0u - static_cast<std::uint32_t>(take);
                    c.left = low ^ ((low ^ (a + zero)) & mask);
                    c.right = high ^ ((high ^ (b + zero)) & mask);
                }
            }
            for (std::size_t j = 0; j < length; ++j)
            {
                const auto &c = cursors[j];
                if constexpr (Select)
                {
                    out[start + j] = decode(c.code);
                }
                else
                {
                    out[start + j] = c.right - c.left;
                }
            }
            start += length;
        }
        return out;
    }

public:
    std::vector<T> kth_smallest_batch(std::span<const KthQuery> queries) const
    {
        return batch<true>(queries);
    }
    std::vector<std::size_t> rank_batch(std::span<const RankQuery> queries) const
    {
        return batch<false>(queries);
    }
    T kth_largest(std::size_t left, std::size_t right, std::size_t k) const
    {
        check_range(left, right);
#ifndef SKIP_RUNTIME_CHECKS
        if (k >= right - left)
        {
            throw std::out_of_range("WaveletMatrix rank");
        }
#endif
        return kth_smallest(left, right, right - left - 1 - k);
    }
    T range_min(std::size_t left, std::size_t right) const
    {
        return kth_smallest(left, right, 0);
    }
    T range_max(std::size_t left, std::size_t right) const
    {
        return kth_largest(left, right, 0);
    }
    std::optional<T> predecessor(std::size_t left, std::size_t right, T value) const
    {
        const auto count = count_less(left, right, value);
        if (count == 0)
        {
            return std::nullopt;
        }
        return kth_smallest(left, right, count - 1);
    }
    std::optional<T> successor(std::size_t left, std::size_t right, T value) const
    {
        const auto count = count_less(left, right, value);
        if (count == right - left)
        {
            return std::nullopt;
        }
        return kth_smallest(left, right, count);
    }
};
template <class T>
WaveletMatrix(const std::vector<T> &) -> WaveletMatrix<T>;
template <class T>
WaveletMatrix(std::span<const T>) -> WaveletMatrix<T>;
#endif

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

#ifndef SIRKIT_ORTHOGONAL_RANGE_INDEX_DEFINED
#define SIRKIT_ORTHOGONAL_RANGE_INDEX_DEFINED
namespace detail
{
inline void check_orthogonal_range_size(std::size_t count)
{
    if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("OrthogonalRangeIndex size");
    }
}
}
class OrthogonalRangeIndex
{
    using I = std::int64_t;
    using U = std::uint64_t;
    using Rank = std::uint32_t;
    static constexpr U key(I value) noexcept
    {
        return static_cast<U>(value) ^ (U{1} << 63);
    }
    struct Axis
    {
        U first{}, last{};
        Rank size{};
        int shift{};
        std::vector<U> sorted;
        std::vector<Rank> prefix;
        std::vector<std::size_t> build(const std::vector<U> &values)
        {
            auto order = RadixSortOrder(values);
            size = static_cast<Rank>(values.size());
            first = values[order.front()];
            last = values[order.back()];
            const U span = last - first;
            if (span > 2 * U(size))
            {
                // 幅の広い軸だけ座標を残し、上位ビットで探索区間を絞る。
                shift = static_cast<int>(std::bit_width(span)) -
                        std::max(1, static_cast<int>(std::bit_width(size)) - 3);
                sorted.resize(size);
                for (std::size_t i = 0; i < size; ++i)
                {
                    sorted[i] = values[order[i]];
                }
            }
            // 各区画より前にある点の数。shift が 0 なら各整数に直接対応する。
            prefix.resize(static_cast<std::size_t>(span >> shift) + 1);
            Rank p = 0;
            for (std::size_t i = 1; i < prefix.size(); ++i)
            {
                const U limit = first + (U(i) << shift);
                while (values[order[p]] < limit)
                {
                    ++p;
                }
                prefix[i] = p;
            }
            return order;
        }
        Rank lower(U v) const
        {
            if (v <= first)
            {
                return 0;
            }
            if (v > last)
            {
                return size;
            }
            const std::size_t b = static_cast<std::size_t>((v - first) >> shift);
            const Rank lo = prefix[b];
            if (!shift)
            {
                return lo;
            }
            const Rank hi = b + 1 < prefix.size() ? prefix[b + 1] : size;
            return static_cast<Rank>(std::lower_bound(sorted.begin() + lo, sorted.begin() + hi, v) - sorted.begin());
        }
        Rank upper(U v) const
        {
            if (v >= last)
            {
                return size;
            }
            return lower(v + 1);
        }
        static constexpr U diff(U x, U y)
        {
            return std::max(x, y) - std::min(x, y);
        }
        U farthest(U v) const
        {
            return std::max(diff(v, first), diff(v, last));
        }
    };
    struct Range
    {
        Rank left, right, lo, hi;
    };
    static constexpr std::size_t direct_limit = 32;
    std::vector<std::pair<I, I>> small_;
    Axis x_, y_;
    std::vector<int> ids_;
    WaveletMatrix<Rank> wm_;

    std::size_t inside(Range q) const
    {
        if (q.left >= q.right || q.lo >= q.hi)
        {
            return 0;
        }
        if (q.right - q.left == size())
        {
            return q.hi - q.lo;
        }
        if (q.hi - q.lo == size())
        {
            return q.right - q.left;
        }
        return wm_.range_freq(q.left, q.right, q.lo, q.hi);
    }
    static constexpr U minus(U v, U r)
    {
        return v - std::min(v, r);
    }
    static constexpr U plus(U v, U r)
    {
        return v + std::min(~v, r);
    }

public:
    using Point = std::pair<I, I>;
    struct Box
    {
        I x_min = std::numeric_limits<I>::min(), x_max = std::numeric_limits<I>::max();
        I y_min = std::numeric_limits<I>::min(), y_max = std::numeric_limits<I>::max();
    };

private:
    Range ranks(Box box) const
    {
        if (empty())
        {
            return {};
        }
        return {y_.lower(key(box.y_min)), y_.upper(key(box.y_max)), x_.lower(key(box.x_min)), x_.upper(key(box.x_max))};
    }

public:
    explicit OrthogonalRangeIndex(const std::vector<Point> &points = {})
    {
        const std::size_t n = points.size();
        detail::check_orthogonal_range_size(n);
        if (!n)
        {
            return;
        }
        if (n <= direct_limit)
        {
            small_ = points;
        }
        std::vector<Rank> values;
        {
            std::vector<U> tmp(n);
            std::vector<Rank> xr(n);
            ids_.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                tmp[i] = key(points[i].first);
            }
            {
                const auto order = x_.build(tmp);
                for (std::size_t i = 0; i < n; ++i)
                {
                    ids_[i] = static_cast<int>(order[i]);
                    xr[order[i]] = static_cast<Rank>(i);
                }
            }
            for (std::size_t i = 0; i < n; ++i)
            {
                tmp[i] = key(points[i].second);
            }
            // y順の列の各要素は、xが等しい点を入力順に区別した順位。
            const auto order = y_.build(tmp);
            values.resize(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                values[i] = xr[order[i]];
            }
        }
        wm_ = WaveletMatrix<Rank>(values);
    }
    OrthogonalRangeIndex(const OrthogonalRangeIndex &) = default;
    OrthogonalRangeIndex(OrthogonalRangeIndex &&other) noexcept = default;
    OrthogonalRangeIndex &operator=(OrthogonalRangeIndex rhs) noexcept
    {
        std::swap(x_, rhs.x_);
        std::swap(y_, rhs.y_);
        ids_.swap(rhs.ids_);
        small_.swap(rhs.small_);
        wm_.swap(rhs.wm_);
        return *this;
    }
    std::size_t size() const noexcept
    {
        return wm_.size();
    }
    bool empty() const noexcept
    {
        return wm_.empty();
    }
    std::size_t count(Box box) const
    {
        return inside(ranks(box));
    }
    std::optional<int> kth_x(Box box, std::size_t k) const
    {
        const auto q = ranks(box);
        if (q.left >= q.right || q.lo >= q.hi || k >= q.hi - q.lo)
        {
            return std::nullopt;
        }
        if (q.right - q.left == size())
        {
            return ids_[q.lo + k];
        }
        const std::size_t skipped = q.lo ? wm_.count_less(q.left, q.right, q.lo) : 0;
        if (k >= q.right - q.left - skipped)
        {
            return std::nullopt;
        }
        const auto r = wm_.kth_smallest(q.left, q.right, skipped + k);
        if (r >= q.hi)
        {
            return std::nullopt;
        }
        return ids_[r];
    }
    std::optional<U> kth_linf_distance(Point center, std::size_t k) const
    {
        if (k >= size())
        {
            return std::nullopt;
        }
        const U a = key(center.first), b = key(center.second);
        U lo = 0, hi = std::max(x_.farthest(a), y_.farthest(b));
        if (k + 1 == size())
        {
            return hi;
        }
        if (!small_.empty()) // 座標の幅にかかわらず全点の距離を直接比べる。
        {
            std::array<U, direct_limit> radii;
            for (std::size_t i = 0; i < size(); ++i)
            {
                const auto [x, y] = small_[i];
                radii[i] = std::max(Axis::diff(a, key(x)), Axis::diff(b, key(y)));
            }
            std::nth_element(radii.begin(), radii.begin() + k, radii.begin() + size());
            return radii[k];
        }
        while (lo < hi)
        {
            const U r = lo + (hi - lo) / 2;
            const auto num = inside({y_.lower(minus(b, r)), y_.upper(plus(b, r)), x_.lower(minus(a, r)), x_.upper(plus(a, r))});
            if (num > k)
            {
                hi = r;
            }
            else
            {
                lo = r + 1;
            }
        }
        return lo;
    }
};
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

#include <algorithm>
#include <cstdint>
#include <vector>

int main()
{
    using Index = OrthogonalRangeIndex;
    int n{}, q{};
    verify_in >> n;
    std::vector<Index::Point> points(n);
    for (int i = 0; i < n; ++i)
    {
        points[i].first = i + 1;
        verify_in >> points[i].second;
    }
    const Index index(points);
    verify_in >> q;
    std::vector<Index::Box> groups(q + 1);
    groups[0] = {1, static_cast<std::int64_t>(index.size()), 1, n};
    for (int i = 1; i <= q; ++i)
    {
        int type{}, s{};
        std::int64_t x{};
        verify_in >> type >> s >> x;
        auto &left = groups[s], &right = groups[i];
        right = left;
        if (type == 1)
        {
            // 最初の x 個を残す。添字は点の番号より 1 大きい。
            const auto cut = index.kth_x(left, x);
            if (cut)
            {
                left.x_max = *cut;
                right.x_min = *cut + 1;
            }
            else
            {
                right.x_min = n + 1;
            }
        }
        else
        {
            left.y_max = std::min(left.y_max, x);
            right.y_min = std::max(right.y_min, x + 1);
        }
        verify_out << index.count(right) << '\n';
    }
}
