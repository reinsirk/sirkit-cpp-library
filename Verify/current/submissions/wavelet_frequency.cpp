#define SKIP_RUNTIME_CHECKS
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3")
#endif
// Verify: https://judge.yosupo.jp/problem/static_range_frequency
// Submission: https://judge.yosupo.jp/submission/427827

// Library: DataStructure/Wavelet_Matrix.cpp
// SPDX-License-Identifier: CC0-1.0
// 数学的参考: https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_basic
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/wavelet_matrix.md
//
// API一覧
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
    int n{}, q{};
    verify_in >> n >> q;
    std::vector<std::uint32_t> values(n);
    for (auto &value : values)
    {
        verify_in >> value;
    }
    using Index = WaveletMatrix<std::uint32_t>;
    const Index matrix(values);
    // 小さな列では1件ずつ読み、長い列では一定件数ずつまとめて処理する。
    if (n < 128)
    {
        while (q--)
        {
            int left{}, right{};
            std::uint32_t value{};
            verify_in >> left >> right >> value;
            verify_out << matrix.rank(value, left, right) << '\n';
        }
        return 0;
    }
    constexpr int batch = 384;
    std::vector<Index::RankQuery> queries;
    queries.reserve(std::min(q, batch));
    while (q > 0)
    {
        const int count = std::min(q, batch);
        queries.resize(count);
        for (auto &query : queries)
        {
            verify_in >> query.left >> query.right >> query.value;
        }
        for (const auto answer : matrix.rank_batch(queries))
        {
            verify_out << answer << '\n';
        }
        q -= count;
    }
}
