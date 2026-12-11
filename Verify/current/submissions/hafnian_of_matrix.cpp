#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: ce6dca59e0a2ff432f4d3fd45d8c3a765dfd0a9ddc0b8cf06e2e625495031275
// Verify: https://judge.yosupo.jp/problem/hafnian_of_matrix
// Submission: https://judge.yosupo.jp/submission/422922

// Library: Math/Hafnian.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（包除原理で頂点対を消去）: https://arxiv.org/abs/1107.4466
// 参考（固定頂点対と交互閉路）: https://judge.yosupo.jp/submission/419483
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/hafnian.md
//
// API一覧
// hafnian(matrix): 対称行列の上三角から、完全マッチングごとの辺重みの積を合計する。
// N×Nのvector<vector<T>>で、N<=40。対角・下三角の値は参照しない。N=0は1、奇数なら0。
// 可換環Tの加減乗算を使う。O(N²・2^(N/2))回のT演算、O(N^4)領域。
// hafnian_mod_998244353(matrix): uint32_tの行列から法998244353で同じ和を求める。
// N<=40。O(N²・2^(N/2))時間、O(N・2^(N/2))領域。重みは法で正規化する。
//
// [同梱の集合冪級数]
// subset_convolution(a,b): maskごとに、要素を重複なく分ける組の a[sub]*b[mask^sub] の和を返す。
// set_series_exp(f): 定数項（添字0）が0の集合冪級数を指数化する。
// set_series_log(f): 定数項（添字0）が1の集合冪級数の対数を取る。
// いずれも法998244353。同じ長さ2^nのuint32_t列を渡し、nは0..20。uint32_t全域を法で正規化する。
// 要素は集合のビットマスクで添字を付ける。nを全集合の要素数とし、各O((n+1)^2*2^n)時間・O(2^n)領域。
// 対応するx86のGCC・ClangではAVX2を使う。AVX-512F対象のビルドやSIRKIT_ENABLE_AVX512で512ビット経路も有効。
// ARM64でNeonを使用できるビルドでは、和集合の積にNeonを使う。
// SIRKIT_DISABLE_SIMDを定義すると標準C++経路を選ぶ。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#define SIRKIT_SET_POWER_SERIES_NEON
#endif

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && \
    (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#define SIRKIT_HAFNIAN_AVX2 1
#else
#define SIRKIT_HAFNIAN_AVX2 0
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SET_POWER_SERIES_DEFINED
#define SIRKIT_SET_POWER_SERIES_DEFINED
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__)) && \
    (defined(__AVX512F__) || defined(SIRKIT_ENABLE_AVX512))
#define SIRKIT_SET_POWER_SERIES_AVX512
#endif
namespace detail
{
inline constexpr std::uint32_t kSetSeriesMod = 998244353;
inline constexpr std::size_t kSetSeriesMaxSize = std::size_t{1} << 20;
inline constexpr std::uint32_t kSetSeriesMontgomeryInverse = 998244351;
static_assert(kSetSeriesMod * kSetSeriesMontgomeryInverse == ~std::uint32_t{0});
inline constexpr auto kSetSeriesRadix = (std::uint64_t{1} << 32) % kSetSeriesMod;
inline constexpr std::uint32_t kSetSeriesRadixSquared = kSetSeriesRadix * kSetSeriesRadix % kSetSeriesMod;

inline std::size_t SubsetInsertBit(std::size_t index, std::size_t bit) noexcept
{
    return index + (index & ~(bit - 1)) + bit;
}

inline bool SubsetUseSimd() noexcept
{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    return __builtin_cpu_supports("avx2");
#elif defined(SIRKIT_SET_POWER_SERIES_NEON)
    return true;
#else
    return false;
#endif
}

inline void CheckSetSeriesSize(std::size_t size)
{
    if (!std::has_single_bit(size) || size > kSetSeriesMaxSize)
    {
        throw std::length_error("set power series: expected a power of two up to 2^20");
    }
}

inline std::uint32_t SubsetAdd(std::uint32_t a, std::uint32_t b) noexcept
{
    const auto sum = a + b;
    return std::min(sum, sum - kSetSeriesMod);
}

inline std::uint32_t SubsetSubtract(std::uint32_t a, std::uint32_t b) noexcept
{
    const auto difference = a - b;
    return std::min(difference, difference + kSetSeriesMod);
}

inline std::uint32_t SubsetMultiply(std::uint32_t a, std::uint32_t b) noexcept
{
    return std::uint64_t(a) * b % kSetSeriesMod;
}

template <bool Inverse>
inline void SubsetButterfly(std::uint32_t *dest, const std::uint32_t *source, std::size_t length)
{
    for (std::size_t i = 0; i < length; ++i)
    {
        if constexpr (Inverse)
        {
            dest[i] = SubsetSubtract(dest[i], source[i]);
        }
        else
        {
            dest[i] = SubsetAdd(dest[i], source[i]);
        }
    }
}

// 2列をまとめて32 KiBに収める。大きい配列では上位桁を処理してから小区間へ分ける。
inline constexpr std::size_t kSetSeriesTile = 4096;
template <bool Inverse>
inline void SubsetRadixFour(std::uint32_t *values, std::size_t stride)
{
    for (std::size_t i = 0; i < stride; ++i)
    {
        const auto a = values[i];
        const auto b = values[i + stride];
        const auto c = values[i + 2 * stride];
        const auto d = values[i + 3 * stride];
        std::uint32_t last;
        if constexpr (Inverse)
        {
            values[i + stride] = SubsetSubtract(b, a);
            values[i + 2 * stride] = SubsetSubtract(c, a);
            last = (d + a + 2 * kSetSeriesMod) - b - c;
        }
        else
        {
            values[i + stride] = SubsetAdd(b, a);
            values[i + 2 * stride] = SubsetAdd(c, a);
            last = d + a + b + c;
        }
        // 最大4項なので、加減算の結果を32ビットに収めたまま2回の減算で正規化できる。
        last = std::min(last, last - 2 * kSetSeriesMod);
        values[i + 3 * stride] = std::min(last, last - kSetSeriesMod);
    }
}

template <bool Inverse>
inline void SubsetTransform(std::uint32_t *values, std::size_t length)
{
    std::size_t stride = 1;
    for (; stride * 4 <= length; stride *= 4)
    {
        for (std::size_t block = 0; block < length; block += 4 * stride)
        {
            SubsetRadixFour<Inverse>(values + block, stride);
        }
    }
    if (stride < length)
    {
        SubsetButterfly<Inverse>(values + stride, values, stride);
    }
}

inline void SubsetUnionProductScalar(std::uint32_t *a, std::uint32_t *b, std::size_t length)
{
    if (length <= kSetSeriesTile)
    {
        SubsetTransform<false>(a, length);
        SubsetTransform<false>(b, length);
        for (std::size_t i = 0; i < length; ++i)
        {
            a[i] = SubsetMultiply(a[i], b[i]);
        }
        SubsetTransform<true>(a, length);
        return;
    }
    const auto quarter = length / 4;
    SubsetRadixFour<false>(a, quarter);
    SubsetRadixFour<false>(b, quarter);
    for (std::size_t k = 0; k < 4; ++k)
    {
        SubsetUnionProductScalar(a + k * quarter, b + k * quarter, quarter);
    }
    SubsetRadixFour<true>(a, quarter);
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
template <bool Inverse>
[[gnu::target("avx2")]] inline __m256i SubsetCombineAvx2(__m256i destination, __m256i source)
{
    const auto modulus = _mm256_set1_epi32(kSetSeriesMod);
    if constexpr (Inverse)
    {
        const auto difference = _mm256_sub_epi32(destination, source);
        return _mm256_min_epu32(difference, _mm256_add_epi32(difference, modulus));
    }
    else
    {
        const auto sum = _mm256_add_epi32(destination, source);
        return _mm256_min_epu32(sum, _mm256_sub_epi32(sum, modulus));
    }
}

[[gnu::target("avx2")]] inline __m256i SubsetLoadAvx2(const std::uint32_t *address)
{
    return _mm256_loadu_si256(reinterpret_cast<const __m256i *>(address));
}

[[gnu::target("avx2")]] inline void SubsetStoreAvx2(std::uint32_t *address, __m256i value)
{
    _mm256_storeu_si256(reinterpret_cast<__m256i *>(address), value);
}

template <bool Inverse>
[[gnu::target("avx2")]] inline void SubsetFourPacksAvx2(
    std::uint32_t *values, std::size_t stride, __m256i &zero, __m256i &one, __m256i &two, __m256i &three)
{
    zero = SubsetLoadAvx2(values);
    const auto second = SubsetLoadAvx2(values + stride);
    one = SubsetCombineAvx2<Inverse>(second, zero);
    two = SubsetCombineAvx2<Inverse>(SubsetLoadAvx2(values + 2 * stride), zero);
    three = SubsetCombineAvx2<Inverse>(
        SubsetCombineAvx2<Inverse>(SubsetLoadAvx2(values + 3 * stride), second), two);
}

template <bool Inverse>
[[gnu::target("avx2")]] inline void SubsetRadixFourAvx2(std::uint32_t *values, std::size_t stride)
{
    for (std::size_t i = 0; i < stride; i += 8)
    {
        auto *start = values + i;
        __m256i zero, one, two, three;
        SubsetFourPacksAvx2<Inverse>(start, stride, zero, one, two, three);
        SubsetStoreAvx2(start + stride, one);
        SubsetStoreAvx2(start + 2 * stride, two);
        SubsetStoreAvx2(start + 3 * stride, three);
    }
}

template <bool Inverse>
[[gnu::target("avx2")]] inline void SubsetRadixEightAvx2(std::uint32_t *values, std::size_t stride)
{
    for (std::size_t i = 0; i < stride; i += 8)
    {
        auto *start = values + i;
        __m256i a0, a1, a2, a3;
        SubsetFourPacksAvx2<Inverse>(start, stride, a0, a1, a2, a3);
        SubsetStoreAvx2(start + stride, a1);
        SubsetStoreAvx2(start + 2 * stride, a2);
        SubsetStoreAvx2(start + 3 * stride, a3);

        __m256i b0, b1, b2, b3;
        SubsetFourPacksAvx2<Inverse>(start + 4 * stride, stride, b0, b1, b2, b3);
        SubsetStoreAvx2(start + 4 * stride, SubsetCombineAvx2<Inverse>(b0, a0));
        SubsetStoreAvx2(start + 5 * stride, SubsetCombineAvx2<Inverse>(b1, a1));
        SubsetStoreAvx2(start + 6 * stride, SubsetCombineAvx2<Inverse>(b2, a2));
        SubsetStoreAvx2(start + 7 * stride, SubsetCombineAvx2<Inverse>(b3, a3));
    }
}

template <bool Inverse>
[[gnu::target("avx2")]] inline void SubsetTransformAvx2(std::uint32_t *values, std::size_t length)
{
    // 下位3ビットの変換は8係数をレジスタに載せたまま行う。
    for (std::size_t i = 0; i < length; i += 8)
    {
        auto pack = SubsetLoadAvx2(values + i);
        pack = SubsetCombineAvx2<Inverse>(pack, _mm256_slli_epi64(pack, 32));
        pack = SubsetCombineAvx2<Inverse>(pack, _mm256_slli_si256(pack, 8));
        pack = SubsetCombineAvx2<Inverse>(pack, _mm256_permute2x128_si256(pack, pack, 0x08));
        SubsetStoreAvx2(values + i, pack);
    }
    std::size_t stride = 8;
    for (; stride * 8 <= length; stride *= 8)
    {
        for (std::size_t block = 0; block < length; block += 8 * stride)
        {
            SubsetRadixEightAvx2<Inverse>(values + block, stride);
        }
    }
    if (stride * 4 == length)
    {
        SubsetRadixFourAvx2<Inverse>(values, stride);
    }
    else if (stride < length)
    {
        for (std::size_t i = 0; i < stride; i += 8)
        {
            SubsetStoreAvx2(values + stride + i, SubsetCombineAvx2<Inverse>(
                SubsetLoadAvx2(values + stride + i), SubsetLoadAvx2(values + i)));
        }
    }
}

[[gnu::target("avx2")]] inline __m256i SubsetMontgomeryReduceAvx2(__m256i product)
{
    const auto negative_inverse = _mm256_set1_epi32(kSetSeriesMontgomeryInverse);
    const auto modulus = _mm256_set1_epi32(kSetSeriesMod);
    const auto correction = _mm256_mul_epu32(product, negative_inverse);
    return _mm256_srli_epi64(_mm256_add_epi64(product, _mm256_mul_epu32(correction, modulus)), 32);
}

template <bool BothCanonical = false>
[[gnu::target("avx2")]] inline __m256i SubsetMontgomeryMultiplyAvx2(__m256i a, __m256i b)
{
    auto even = SubsetMontgomeryReduceAvx2(_mm256_mul_epu32(a, b));
    auto odd = SubsetMontgomeryReduceAvx2(_mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b, 32)));
    if constexpr (BothCanonical)
    {
        // 通常表現同士の積では、最初の還元で除いた 2^32 を掛け戻す。
        const auto radix_squared = _mm256_set1_epi32(kSetSeriesRadixSquared);
        even = SubsetMontgomeryReduceAvx2(_mm256_mul_epu32(even, radix_squared));
        odd = SubsetMontgomeryReduceAvx2(_mm256_mul_epu32(odd, radix_squared));
    }
    const auto value = _mm256_or_si256(even, _mm256_slli_epi64(odd, 32));
    return _mm256_min_epu32(value, _mm256_sub_epi32(value, _mm256_set1_epi32(kSetSeriesMod)));
}

[[gnu::target("avx2")]] inline __m256i SubsetNormalizeAvx2(__m256i value)
{
    // uint32_t全域を3回の条件付き減算で法未満にする。
    for (const auto multiple : {4, 2, 1})
    {
        const auto modulus = _mm256_set1_epi32(std::bit_cast<std::int32_t>(multiple * kSetSeriesMod));
        value = _mm256_min_epu32(value, _mm256_sub_epi32(value, modulus));
    }
    return value;
}

[[gnu::target("avx2")]] inline void SubsetNormalizeInputsAvx2(
    std::uint32_t *left, std::uint32_t *right, std::span<const std::uint32_t> a,
    std::span<const std::uint32_t> b)
{
    for (std::size_t i = 0; i < a.size(); i += 8)
    {
        SubsetStoreAvx2(left + i, SubsetNormalizeAvx2(SubsetLoadAvx2(a.data() + i)));
        SubsetStoreAvx2(right + i, SubsetNormalizeAvx2(SubsetLoadAvx2(b.data() + i)));
    }
}

// 下位3ビットのどれかを固定したスライスは、連続16係数から8係数を取り出す。
template <unsigned Bit>
[[gnu::target("avx2")]] inline __m256i SubsetGatherAvx2(const std::uint32_t *position)
{
    static_assert(Bit == 1 || Bit == 2 || Bit == 4);
    auto first = SubsetLoadAvx2(position);
    auto second = SubsetLoadAvx2(position + 8);
    if constexpr (Bit == 1)
    {
        first = _mm256_shuffle_epi32(first, _MM_SHUFFLE(3, 1, 3, 1));
        second = _mm256_shuffle_epi32(second, _MM_SHUFFLE(3, 1, 3, 1));
        first = _mm256_permute4x64_epi64(first, _MM_SHUFFLE(3, 1, 2, 0));
        second = _mm256_permute4x64_epi64(second, _MM_SHUFFLE(3, 1, 2, 0));
    }
    else if constexpr (Bit == 2)
    {
        first = _mm256_permute4x64_epi64(first, _MM_SHUFFLE(2, 0, 3, 1));
        second = _mm256_permute4x64_epi64(second, _MM_SHUFFLE(2, 0, 3, 1));
    }
    return _mm256_permute2x128_si256(first, second, Bit == 4 ? 0x31 : 0x20);
}

template <unsigned Bit>
[[gnu::target("avx2")]] inline void SubsetScatterAvx2(std::uint32_t *position, __m256i correction)
{
    // 固定ビットを除いた添字から補正値を戻し、固定ビットが立つレーンだけ更新する。
    constexpr auto lane = [](int i) { return (i & (Bit - 1)) + ((i >> 1) & ~(Bit - 1)); };
    constexpr int mask = Bit == 1 ? 0xaa : Bit == 2 ? 0xcc : 0xf0;
    const auto indices = _mm256_setr_epi32(lane(0), lane(1), lane(2), lane(3), lane(4), lane(5), lane(6), lane(7));
    const auto first = SubsetLoadAvx2(position);
    const auto second = SubsetLoadAvx2(position + 8);
    const auto first_correction = _mm256_permutevar8x32_epi32(correction, indices);
    const auto second_correction = _mm256_permutevar8x32_epi32(correction, _mm256_add_epi32(indices, _mm256_set1_epi32(4)));
    SubsetStoreAvx2(position, _mm256_blend_epi32(first, SubsetCombineAvx2<true>(first, first_correction), mask));
    SubsetStoreAvx2(position + 8, _mm256_blend_epi32(second, SubsetCombineAvx2<true>(second, second_correction), mask));
}

template <unsigned PackedBit>
[[gnu::target("avx2")]] inline void SubsetWeightInputsAvx2(
    std::uint32_t *left, std::uint32_t *right, const std::uint32_t *a, const std::uint32_t *b,
    std::span<const std::uint32_t> low, std::span<const std::uint32_t> high, std::size_t bit)
{
    // 上下の重みの積をMontgomery表現にし、乗算の結果は通常の剰余へ戻す。
    // 入力係数がuint32_t全域でも、もう一方が法未満なら還元後は2倍の法未満。
    for (std::size_t h = 0; h < high.size(); ++h)
    {
        const auto shifted_high = _mm256_set1_epi32(SubsetMultiply(high[h], kSetSeriesRadixSquared));
        const auto row = h * low.size();
        for (std::size_t i = 0; i < low.size(); i += 8)
        {
            const auto position = row + i;
            const auto scale = SubsetMontgomeryMultiplyAvx2(SubsetLoadAvx2(low.data() + i), shifted_high);
            __m256i x, y;
            if constexpr (PackedBit == 0)
            {
                const auto input = SubsetInsertBit(position, bit);
                x = SubsetLoadAvx2(a + input);
                y = SubsetLoadAvx2(b + input);
            }
            else
            {
                x = SubsetGatherAvx2<PackedBit>(a + 2 * position);
                y = SubsetGatherAvx2<PackedBit>(b + 2 * position);
            }
            SubsetStoreAvx2(left + position, SubsetMontgomeryMultiplyAvx2(x, scale));
            SubsetStoreAvx2(right + position, SubsetMontgomeryMultiplyAvx2(y, scale));
        }
    }
}

template <unsigned PackedBit>
[[gnu::target("avx2")]] inline void SubsetCorrectAvx2(
    std::uint32_t *result, const std::uint32_t *left, std::span<const std::uint32_t> inverse_low,
    std::span<const std::uint32_t> inverse_high, std::size_t bit)
{
    for (std::size_t h = 0; h < inverse_high.size(); ++h)
    {
        const auto shifted_high = _mm256_set1_epi32(SubsetMultiply(inverse_high[h], kSetSeriesRadixSquared));
        const auto row = h * inverse_low.size();
        for (std::size_t i = 0; i < inverse_low.size(); i += 8)
        {
            const auto position = row + i;
            const auto scale = SubsetMontgomeryMultiplyAvx2(SubsetLoadAvx2(inverse_low.data() + i), shifted_high);
            const auto correction = SubsetMontgomeryMultiplyAvx2(SubsetLoadAvx2(left + position), scale);
            if constexpr (PackedBit == 0)
            {
                auto *destination = result + SubsetInsertBit(position, bit);
                SubsetStoreAvx2(destination, SubsetCombineAvx2<true>(SubsetLoadAvx2(destination), correction));
            }
            else
            {
                SubsetScatterAvx2<PackedBit>(result + 2 * position, correction);
            }
        }
    }
}

[[gnu::target("avx2")]] inline void SubsetUnionProductAvx2(std::uint32_t *a, std::uint32_t *b, std::size_t length)
{
    if (length <= kSetSeriesTile)
    {
        SubsetTransformAvx2<false>(a, length);
        SubsetTransformAvx2<false>(b, length);
        for (std::size_t i = 0; i < length; i += 8)
        {
            SubsetStoreAvx2(a + i,
                            SubsetMontgomeryMultiplyAvx2<true>(SubsetLoadAvx2(a + i), SubsetLoadAvx2(b + i)));
        }
        SubsetTransformAvx2<true>(a, length);
        return;
    }
    const auto tile = length / 8;
    SubsetRadixEightAvx2<false>(a, tile);
    SubsetRadixEightAvx2<false>(b, tile);
    for (std::size_t k = 0; k < 8; ++k)
    {
        SubsetUnionProductAvx2(a + k * tile, b + k * tile, tile);
    }
    SubsetRadixEightAvx2<true>(a, tile);
}

#ifdef SIRKIT_SET_POWER_SERIES_AVX512
template <bool Inverse>
[[gnu::target("avx512f")]] inline __m512i SubsetCombineAvx512(__m512i destination, __m512i source)
{
    const auto modulus = _mm512_set1_epi32(kSetSeriesMod);
    if constexpr (Inverse)
    {
        const auto difference = _mm512_sub_epi32(destination, source);
        return _mm512_min_epu32(difference, _mm512_add_epi32(difference, modulus));
    }
    else
    {
        const auto sum = _mm512_add_epi32(destination, source);
        return _mm512_min_epu32(sum, _mm512_sub_epi32(sum, modulus));
    }
}

template <bool Inverse>
[[gnu::target("avx512f")]] inline void SubsetRadixFourAvx512(std::uint32_t *values, std::size_t stride)
{
    for (std::size_t i = 0; i < stride; i += 16)
    {
        auto *start = values + i;
        const auto a = _mm512_loadu_si512(start);
        const auto b = _mm512_loadu_si512(start + stride);
        const auto c = _mm512_loadu_si512(start + 2 * stride);
        const auto d = _mm512_loadu_si512(start + 3 * stride);
        const auto one = SubsetCombineAvx512<Inverse>(b, a);
        const auto two = SubsetCombineAvx512<Inverse>(c, a);
        const auto three = SubsetCombineAvx512<Inverse>(SubsetCombineAvx512<Inverse>(d, b), two);
        _mm512_storeu_si512(start + stride, one);
        _mm512_storeu_si512(start + 2 * stride, two);
        _mm512_storeu_si512(start + 3 * stride, three);
    }
}

template <bool Inverse>
[[gnu::target("avx512f")]] inline void SubsetTransformAvx512(std::uint32_t *values, std::size_t length)
{
    constexpr auto swap_adjacent = static_cast<_MM_PERM_ENUM>(_MM_SHUFFLE(2, 3, 0, 1));
    constexpr auto swap_halves = static_cast<_MM_PERM_ENUM>(_MM_SHUFFLE(1, 0, 3, 2));
    for (std::size_t i = 0; i < length; i += 16)
    {
        auto pack = _mm512_loadu_si512(values + i);
        // ビットが立つレーンだけ、そのビットを落としたレーンの係数を受け取る。
        pack = SubsetCombineAvx512<Inverse>(pack, _mm512_maskz_shuffle_epi32(0xaaaa, pack, swap_adjacent));
        pack = SubsetCombineAvx512<Inverse>(pack, _mm512_maskz_shuffle_epi32(0xcccc, pack, swap_halves));
        pack = SubsetCombineAvx512<Inverse>(pack, _mm512_maskz_shuffle_i32x4(0xf0f0, pack, pack, swap_adjacent));
        pack = SubsetCombineAvx512<Inverse>(pack, _mm512_maskz_shuffle_i32x4(0xff00, pack, pack, swap_halves));
        _mm512_storeu_si512(values + i, pack);
    }
    std::size_t stride = 16;
    for (; stride * 4 <= length; stride *= 4)
    {
        for (std::size_t block = 0; block < length; block += 4 * stride)
        {
            SubsetRadixFourAvx512<Inverse>(values + block, stride);
        }
    }
    if (stride < length)
    {
        for (std::size_t i = 0; i < stride; i += 16)
        {
            auto *destination = values + stride + i;
            _mm512_storeu_si512(destination, SubsetCombineAvx512<Inverse>(
                _mm512_loadu_si512(destination), _mm512_loadu_si512(values + i)));
        }
    }
}

[[gnu::target("avx512f")]] inline __m512i SubsetMontgomeryReduceAvx512(__m512i product)
{
    const auto negative_inverse = _mm512_set1_epi32(kSetSeriesMontgomeryInverse);
    const auto modulus = _mm512_set1_epi32(kSetSeriesMod);
    const auto correction = _mm512_maskz_mul_epu32(0xff, product, negative_inverse);
    const auto adjusted = _mm512_add_epi64(product, _mm512_maskz_mul_epu32(0xff, correction, modulus));
    return _mm512_maskz_srli_epi64(0xff, adjusted, 32);
}

[[gnu::target("avx512f")]] inline __m512i SubsetMultiplyAvx512(__m512i a, __m512i b)
{
    const auto even = SubsetMontgomeryReduceAvx512(_mm512_maskz_mul_epu32(0xff, a, b));
    const auto odd = SubsetMontgomeryReduceAvx512(_mm512_maskz_mul_epu32(
        0xff, _mm512_maskz_srli_epi64(0xff, a, 32), _mm512_maskz_srli_epi64(0xff, b, 32)));
    const auto radix_squared = _mm512_set1_epi32(kSetSeriesRadixSquared);
    const auto even_restored = SubsetMontgomeryReduceAvx512(_mm512_maskz_mul_epu32(0xff, even, radix_squared));
    const auto odd_restored = SubsetMontgomeryReduceAvx512(_mm512_maskz_mul_epu32(0xff, odd, radix_squared));
    const auto value = _mm512_or_si512(even_restored, _mm512_maskz_slli_epi64(0xff, odd_restored, 32));
    return _mm512_min_epu32(value, _mm512_sub_epi32(value, _mm512_set1_epi32(kSetSeriesMod)));
}

[[gnu::target("avx512f")]] inline void SubsetUnionProductAvx512(std::uint32_t *a, std::uint32_t *b, std::size_t length)
{
    if (length <= kSetSeriesTile)
    {
        SubsetTransformAvx512<false>(a, length);
        SubsetTransformAvx512<false>(b, length);
        for (std::size_t i = 0; i < length; i += 16)
        {
            _mm512_storeu_si512(a + i, SubsetMultiplyAvx512(_mm512_loadu_si512(a + i), _mm512_loadu_si512(b + i)));
        }
        SubsetTransformAvx512<true>(a, length);
        return;
    }
    const auto quarter = length / 4;
    SubsetRadixFourAvx512<false>(a, quarter);
    SubsetRadixFourAvx512<false>(b, quarter);
    for (std::size_t k = 0; k < 4; ++k)
    {
        SubsetUnionProductAvx512(a + k * quarter, b + k * quarter, quarter);
    }
    SubsetRadixFourAvx512<true>(a, quarter);
}
#endif

inline void SubsetUnionProductSimd(std::uint32_t *a, std::uint32_t *b, std::size_t length,
                                   [[maybe_unused]] bool use_avx512)
{
#ifdef SIRKIT_SET_POWER_SERIES_AVX512
    if (use_avx512)
    {
        SubsetUnionProductAvx512(a, b, length);
        return;
    }
#endif
    SubsetUnionProductAvx2(a, b, length);
}
#endif

#ifdef SIRKIT_SET_POWER_SERIES_NEON
template <bool Inverse>
inline uint32x4_t SubsetCombineNeon(uint32x4_t destination, uint32x4_t source) noexcept
{
    const auto modulus = vdupq_n_u32(kSetSeriesMod);
    if constexpr (Inverse)
    {
        const auto difference = vsubq_u32(destination, source);
        return vminq_u32(difference, vaddq_u32(difference, modulus));
    }
    else
    {
        const auto sum = vaddq_u32(destination, source);
        return vminq_u32(sum, vsubq_u32(sum, modulus));
    }
}

inline uint32x2_t SubsetReduceNeon(uint64x2_t product) noexcept
{
    const auto correction = vmul_n_u32(vmovn_u64(product), kSetSeriesMontgomeryInverse);
    return vshrn_n_u64(vmlal_n_u32(product, correction, kSetSeriesMod), 32);
}

inline uint32x4_t SubsetMultiplyNeon(uint32x4_t a, uint32x4_t b) noexcept
{
    const auto low = SubsetReduceNeon(vmull_u32(vget_low_u32(a), vget_low_u32(b)));
    const auto high = SubsetReduceNeon(vmull_high_u32(a, b));
    const auto value = vcombine_u32(SubsetReduceNeon(vmull_n_u32(low, kSetSeriesRadixSquared)),
                                    SubsetReduceNeon(vmull_n_u32(high, kSetSeriesRadixSquared)));
    return vminq_u32(value, vsubq_u32(value, vdupq_n_u32(kSetSeriesMod)));
}

inline uint32x4_t SubsetNormalizeNeon(uint32x4_t value) noexcept
{
    for (const auto multiple : {4, 2, 1})
    {
        value = vminq_u32(value, vsubq_u32(value, vdupq_n_u32(multiple * kSetSeriesMod)));
    }
    return value;
}

template <bool Inverse>
inline void SubsetRadixFourNeon(std::uint32_t *values, std::size_t stride)
{
    for (std::size_t i = 0; i < stride; i += 4)
    {
        auto *start = values + i;
        const auto a = vld1q_u32(start);
        const auto b = vld1q_u32(start + stride);
        const auto c = vld1q_u32(start + 2 * stride);
        const auto d = vld1q_u32(start + 3 * stride);
        const auto one = SubsetCombineNeon<Inverse>(b, a);
        const auto two = SubsetCombineNeon<Inverse>(c, a);
        const auto three = SubsetCombineNeon<Inverse>(SubsetCombineNeon<Inverse>(d, b), two);
        vst1q_u32(start + stride, one);
        vst1q_u32(start + 2 * stride, two);
        vst1q_u32(start + 3 * stride, three);
    }
}

template <bool Inverse>
inline void SubsetTransformNeon(std::uint32_t *values, std::size_t length)
{
    for (std::size_t block = 0; block < length; block += 4)
    {
        SubsetRadixFour<Inverse>(values + block, 1);
    }
    std::size_t stride = 4;
    for (; stride * 4 <= length; stride *= 4)
    {
        for (std::size_t block = 0; block < length; block += 4 * stride)
        {
            SubsetRadixFourNeon<Inverse>(values + block, stride);
        }
    }
    if (stride < length)
    {
        for (std::size_t i = 0; i < stride; i += 4)
        {
            auto *destination = values + stride + i;
            vst1q_u32(destination, SubsetCombineNeon<Inverse>(vld1q_u32(destination), vld1q_u32(values + i)));
        }
    }
}

inline void SubsetUnionProductNeon(std::uint32_t *a, std::uint32_t *b, std::size_t length)
{
    if (length <= kSetSeriesTile)
    {
        SubsetTransformNeon<false>(a, length);
        SubsetTransformNeon<false>(b, length);
        for (std::size_t i = 0; i < length; i += 4)
        {
            vst1q_u32(a + i, SubsetMultiplyNeon(vld1q_u32(a + i), vld1q_u32(b + i)));
        }
        SubsetTransformNeon<true>(a, length);
        return;
    }
    const auto quarter = length / 4;
    SubsetRadixFourNeon<false>(a, quarter);
    SubsetRadixFourNeon<false>(b, quarter);
    for (std::size_t k = 0; k < 4; ++k)
    {
        SubsetUnionProductNeon(a + k * quarter, b + k * quarter, quarter);
    }
    SubsetRadixFourNeon<true>(a, quarter);
}

inline void SubsetNormalizeInputsNeon(
    std::uint32_t *left, std::uint32_t *right, std::span<const std::uint32_t> a, std::span<const std::uint32_t> b)
{
    for (std::size_t i = 0; i < a.size(); i += 4)
    {
        vst1q_u32(left + i, SubsetNormalizeNeon(vld1q_u32(a.data() + i)));
        vst1q_u32(right + i, SubsetNormalizeNeon(vld1q_u32(b.data() + i)));
    }
}
#endif

inline void SubsetUnionProduct(std::uint32_t *a, std::uint32_t *b, std::size_t length,
                               [[maybe_unused]] bool use_simd, [[maybe_unused]] bool use_avx512)
{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    if (use_simd)
    {
        SubsetUnionProductSimd(a, b, length, use_avx512);
        return;
    }
#elif defined(SIRKIT_SET_POWER_SERIES_NEON)
    if (use_simd)
    {
        SubsetUnionProductNeon(a, b, length);
        return;
    }
#endif
    SubsetUnionProductScalar(a, b, length);
}

inline std::vector<std::uint32_t> SetWeightedSubsetProduct(
    std::span<const std::uint32_t> a, std::span<const std::uint32_t> b, unsigned dimensions, bool use_simd)
{
    std::vector<std::uint32_t> result(a.size()), buffer(a.size());
    const bool use_avx512 =
#ifdef SIRKIT_SET_POWER_SERIES_AVX512
        use_simd && a.size() / 2 >= kSetSeriesTile && __builtin_cpu_supports("avx512f");
#else
        false;
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    if (use_simd)
    {
        SubsetNormalizeInputsAvx2(result.data(), buffer.data(), a, b);
    }
    else
#elif defined(SIRKIT_SET_POWER_SERIES_NEON)
    if (use_simd)
    {
        SubsetNormalizeInputsNeon(result.data(), buffer.data(), a, b);
    }
    else
#endif
    {
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            result[i] = a[i] % kSetSeriesMod;
            buffer[i] = b[i] % kSetSeriesMod;
        }
    }
    // まず和集合が一致する組をすべて数える。各要素を両方に含む組は後の補正で引く。
    SubsetUnionProduct(result.data(), buffer.data(), a.size(), use_simd, use_avx512);
    auto left = std::span(buffer).first(buffer.size() / 2);
    auto right = std::span(buffer).last(buffer.size() / 2);
    constexpr auto reciprocal = [] {
        std::array<std::uint32_t, 21> values{};
        values[1] = 1;
        for (unsigned i = 2; i < values.size(); ++i)
        {
            values[i] = kSetSeriesMod - std::uint64_t(kSetSeriesMod / i) *
                values[kSetSeriesMod % i] % kSetSeriesMod;
        }
        return values;
    }();
    // 集合に掛ける重みを上下のビットに分け、小さな表に保存する。
    const auto first_half = (dimensions - 1) / 2;
    std::vector<std::uint32_t> low(std::size_t{1} << first_half);
    std::vector<std::uint32_t> inverse_low(low.size());
    std::vector<std::uint32_t> high(left.size() / low.size());
    std::vector<std::uint32_t> inverse_high(high.size());
    // 共通要素removedを固定すると、重みの残る要素は共通部分だけになる。
    // 非空の共通部分Iに対し、removedをI上で動かしたときの係数の和は補間により1。
    for (unsigned removed = 0; removed < dimensions; ++removed)
    {
        std::array<std::uint32_t, 20> weight{}, inverse{};
        for (unsigned original = 0; original < dimensions; ++original)
        {
            if (original != removed)
            {
                const unsigned j = original - (original > removed);
                const auto distance = original < removed ? removed - original : original - removed;
                auto r = SubsetMultiply(removed + 1, reciprocal[distance]);
                auto inv = SubsetMultiply(distance, reciprocal[removed + 1]);
                weight[j] = original < removed ? r : kSetSeriesMod - r;
                inverse[j] = original < removed ? inv : kSetSeriesMod - inv;
            }
        }
        auto products = [&](auto &dst, auto &recip, unsigned offset)
        {
            dst[0] = recip[0] = 1;
            for (std::size_t i = 1; i < dst.size(); ++i)
            {
                const auto j = offset + std::countr_zero(i);
                const auto prev = i & (i - 1);
                dst[i] = SubsetMultiply(dst[prev], weight[j]);
                recip[i] = SubsetMultiply(recip[prev], inverse[j]);
            }
        };
        products(low, inverse_low, 0);
        products(high, inverse_high, first_half);
        const std::size_t bit = std::size_t{1} << removed;
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if (use_simd)
        {
            const auto slice = [&]<unsigned PackedBit>()
            {
                SubsetWeightInputsAvx2<PackedBit>(left.data(), right.data(), a.data(), b.data(), low, high, bit);
                SubsetUnionProductSimd(left.data(), right.data(), left.size(), use_avx512);
                SubsetCorrectAvx2<PackedBit>(result.data(), left.data(), inverse_low, inverse_high, bit);
            };
            switch (bit)
            {
            case 1:
                slice.template operator()<1>();
                break;
            case 2:
                slice.template operator()<2>();
                break;
            case 4:
                slice.template operator()<4>();
                break;
            default:
                slice.template operator()<0>();
                break;
            }
            continue;
        }
#endif
        // ビットを戻しても連続する範囲ごとに走査する。
        const auto step = std::min(bit, low.size());
        const auto visit = [&](auto &&apply)
        {
            for (std::size_t h = 0; h < high.size(); ++h)
            {
                const auto start = h * low.size();
                for (std::size_t j = 0; j < low.size(); j += step)
                {
                    apply(start + j, SubsetInsertBit(start + j, bit), h, j);
                }
            }
        };
        visit([&](std::size_t i, std::size_t original, std::size_t h, std::size_t j)
        {
            for (std::size_t k = 0; k < step; ++k)
            {
                const auto scale = SubsetMultiply(low[j + k], high[h]);
                left[i + k] = SubsetMultiply(a[original + k], scale);
                right[i + k] = SubsetMultiply(b[original + k], scale);
            }
        });
#if defined(SIRKIT_SET_POWER_SERIES_NEON)
        SubsetUnionProduct(left.data(), right.data(), left.size(), use_simd, use_avx512);
#else
        SubsetUnionProductScalar(left.data(), right.data(), left.size());
#endif
        visit([&](std::size_t i, std::size_t original, std::size_t h, std::size_t j)
        {
            for (std::size_t k = 0; k < step; ++k)
            {
                const auto scale = SubsetMultiply(inverse_low[j + k], inverse_high[h]);
                result[original + k] = SubsetSubtract(result[original + k], SubsetMultiply(left[i + k], scale));
            }
        });
    }
    return result;
}

inline std::vector<std::uint32_t> SetSubsetProduct(std::span<const std::uint32_t> a,
                                                   std::span<const std::uint32_t> b)
{
    const std::size_t n = static_cast<std::size_t>(std::countr_zero(a.size()));
    if (n >= 8)
    {
        return SetWeightedSubsetProduct(a, b, static_cast<unsigned>(n), SubsetUseSimd());
    }
    const std::size_t width = n + 1;
    std::vector<std::uint8_t> ranks(a.size());
    std::vector<std::uint32_t> left(a.size() * width), right(left.size());
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        ranks[i] = static_cast<std::uint8_t>(std::popcount(i));
        left[i * width + ranks[i]] = a[i] % kSetSeriesMod;
        right[i * width + ranks[i]] = b[i] % kSetSeriesMod;
    }

    // 集合の大きさ別に両列のゼータ変換を計算する。
    for (std::size_t step = 1; step < a.size(); step *= 2)
    {
        for (std::size_t block = 0; block < a.size(); block += step * 2)
        {
            for (std::size_t i = block; i < block + step; ++i)
            {
                const auto src = i * width;
                const auto dest = src + step * width;
                for (std::size_t d = 0; d <= ranks[i]; ++d)
                {
                    const auto x = left[dest + d] + left[src + d];
                    const auto y = right[dest + d] + right[src + d];
                    left[dest + d] = x >= kSetSeriesMod ? x - kSetSeriesMod : x;
                    right[dest + d] = y >= kSetSeriesMod ? y - kSetSeriesMod : y;
                }
            }
        }
    }

    // 逆変換で使う次数のみ掛ける。大きい次数から上書きすると、入力を別に保存せずに済む。
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        const std::size_t rank = ranks[i];
        auto *x = left.data() + i * width;
        const auto *y = right.data() + i * width;
        for (std::size_t d = std::min(n, rank * 2) + 1; d > rank;)
        {
            --d;
            const auto first = d - rank;
            std::uint64_t sum = 0;
            for (auto j = first; j <= rank; ++j)
            {
                sum += std::uint64_t{x[j]} * y[d - j];
            }
            x[d] = static_cast<std::uint32_t>(sum % kSetSeriesMod);
        }
    }

    for (std::size_t step = 1; step < a.size(); step *= 2)
    {
        for (std::size_t block = 0; block < a.size(); block += step * 2)
        {
            for (std::size_t i = block; i < block + step; ++i)
            {
                const auto src = i * width;
                const auto dest = src + step * width;
                for (std::size_t d = static_cast<std::size_t>(ranks[i]) + 1; d <= n; ++d)
                {
                    const auto x = left[dest + d];
                    const auto y = left[src + d];
                    left[dest + d] = x >= y ? x - y : x + kSetSeriesMod - y;
                }
            }
        }
    }
    std::vector<std::uint32_t> result(a.size());
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        result[i] = left[i * width + ranks[i]];
    }
    return result;
}
}

inline std::vector<std::uint32_t> subset_convolution(std::span<const std::uint32_t> a,
                                                     std::span<const std::uint32_t> b)
{
    detail::CheckSetSeriesSize(a.size());
#ifndef SKIP_RUNTIME_CHECKS
    if (a.size() != b.size())
    {
        throw std::invalid_argument("subset_convolution: size mismatch");
    }
#endif
    return detail::SetSubsetProduct(a, b);
}

inline std::vector<std::uint32_t> set_series_exp(std::span<const std::uint32_t> f)
{
    detail::CheckSetSeriesSize(f.size());
    if (f[0] % detail::kSetSeriesMod != 0)
    {
        throw std::domain_error("set_series_exp: constant coefficient must be zero modulo 998244353");
    }
    std::vector<std::uint32_t> result(f.size());
    result[0] = 1;
    // x^2=0ならexp(f0 + x f1)=exp(f0)(1 + x f1)。変数を1個ずつ追加する。
    for (std::size_t length = 1; length < f.size(); length *= 2)
    {
        const auto high = detail::SetSubsetProduct(std::span<const std::uint32_t>(result).first(length),
                                                   f.subspan(length, length));
        std::copy(high.begin(), high.end(), result.begin() + length);
    }
    return result;
}

inline std::vector<std::uint32_t> set_series_log(std::span<const std::uint32_t> f)
{
    detail::CheckSetSeriesSize(f.size());
    if (f[0] % detail::kSetSeriesMod != 1)
    {
        throw std::domain_error("set_series_log: constant coefficient must be one modulo 998244353");
    }
    std::vector<std::uint32_t> result(f.size());
    std::vector<std::uint32_t> inverse{1};
    inverse.reserve(f.size() / 2);
    // log(f0 + x f1)=log(f0) + x f1/f0。逆元の追加分は -x f1/f0^2。
    for (std::size_t length = 1; length < f.size(); length *= 2)
    {
        const auto high = detail::SetSubsetProduct(inverse, f.subspan(length, length));
        std::copy(high.begin(), high.end(), result.begin() + length);
        if (length * 2 < f.size())
        {
            const auto next = detail::SetSubsetProduct(inverse, high);
            for (const auto x : next)
            {
                inverse.push_back(x == 0 ? 0 : detail::kSetSeriesMod - x);
            }
        }
    }
    return result;
}
#undef SIRKIT_SET_POWER_SERIES_AVX512
#endif
#undef SIRKIT_SET_POWER_SERIES_NEON

#ifndef SIRKIT_HAFNIAN_DEFINED
#define SIRKIT_HAFNIAN_DEFINED

namespace detail
{
template <class T>
class HafnianComputation
{
public:
    static constexpr std::size_t kMaxOrder = 40;

private:
    using Poly = std::array<T, kMaxOrder / 2 + 1>;
    using Matrix = std::vector<Poly>;

    std::size_t order_;
    std::size_t pairs_;
    std::vector<Matrix> levels_;

    const Poly &edge(const Matrix &matrix, std::size_t i, std::size_t j) const
    {
        return matrix[i * order_ + j];
    }

    static T product_coefficient(const Poly &left, const Poly &right, std::size_t degree)
    {
        T value{};
        for (std::size_t l = 0; l <= degree; ++l)
        {
            value += left[l] * right[degree - l];
        }
        return value;
    }

    T four_vertices(const Matrix &matrix, std::size_t a, const Poly &weight) const
    {
        const auto b = a + 1;
        const auto c = a + 2;
        const auto d = a + 3;
        T result{};
        for (std::size_t i = 0; i <= pairs_ - 2; ++i)
        {
            const auto degree = pairs_ - 2 - i;
            const auto matchings = product_coefficient(edge(matrix, a, b), edge(matrix, c, d), degree) +
                                   product_coefficient(edge(matrix, a, c), edge(matrix, b, d), degree) +
                                   product_coefficient(edge(matrix, a, d), edge(matrix, b, c), degree);
            result += weight[i] * matchings;
        }
        return result;
    }

    T remove_pairs(const Matrix &matrix, std::size_t a, const Poly &weight)
    {
        const auto b = a + 1;
        if (a + 2 == order_)
        {
            return product_coefficient(weight, edge(matrix, a, b), pairs_ - 1);
        }
        if (a + 4 == order_)
        {
            return four_vertices(matrix, a, weight);
        }

        // z付きで頂点対を消去する。負側との差を取ると、その頂点対を使わない項が消える。
        // zの次数N/2では、各頂点対をちょうど1回使った完全マッチングだけが残る。
        const auto without = remove_pairs(matrix, a + 2, weight);
        Poly with_weight = weight;
        for (std::size_t d = 1; d <= pairs_; ++d)
        {
            with_weight[d] += product_coefficient(weight, edge(matrix, a, b), d - 1);
        }
        auto &contracted = levels_[a / 2 + 1];
        for (std::size_t i = a + 2; i < order_; ++i)
        {
            for (std::size_t j = i + 1; j < order_; ++j)
            {
                auto &next = contracted[i * order_ + j];
                const auto &original = edge(matrix, i, j);
                next[0] = original[0];
                for (std::size_t d = 1; d < pairs_; ++d)
                {
                    next[d] = original[d] + product_coefficient(edge(matrix, a, i), edge(matrix, b, j), d - 1) +
                              product_coefficient(edge(matrix, a, j), edge(matrix, b, i), d - 1);
                }
            }
        }
        return remove_pairs(contracted, a + 2, with_weight) - without;
    }

public:
    explicit HafnianComputation(const std::vector<std::vector<T>> &matrix)
        : order_(matrix.size()), pairs_(order_ / 2), levels_(pairs_, Matrix(order_ * order_))
    {
        for (std::size_t i = 0; i < order_; ++i)
        {
            for (std::size_t j = i + 1; j < order_; ++j)
            {
                levels_[0][i * order_ + j][0] = matrix[i][j];
            }
        }
    }

    T evaluate()
    {
        Poly weight{};
        weight[0] = T{1};
        return remove_pairs(levels_[0], 0, weight);
    }
};

using HafnianResidueMatrix = std::array<std::array<std::uint32_t, 40>, 40>;

struct HafnianDotPair
{
    std::uint32_t left, right;
};

inline std::uint32_t HafnianReduceFour(const std::uint64_t *parts) noexcept
{
    constexpr auto radix_mod = ((std::uint64_t{1} << 63) % kSetSeriesMod) * 2 % kSetSeriesMod;
    std::uint64_t sum = parts[0], carry = 0;
    for (int i = 1; i < 4; ++i)
    {
        const auto next = sum + parts[i];
        carry += next < sum;
        sum = next;
    }
    return static_cast<std::uint32_t>((sum % kSetSeriesMod + carry * radix_mod) % kSetSeriesMod);
}

struct HafnianScalarDot
{
    template <int Width>
    HafnianDotPair operator()(const std::uint32_t *row, const std::uint32_t *a,
                              const std::uint32_t *b) const noexcept
    {
        std::uint64_t left[4]{}, right[4]{};
        for (int i = 0; i < Width; i += 4)
        {
            for (int j = 0; j < 4; ++j)
            {
                const auto value = std::uint64_t{row[i + j]};
                left[j] += value * a[i + j];
                right[j] += value * b[i + j];
            }
        }
        return {HafnianReduceFour(left), HafnianReduceFour(right)};
    }
};

#if SIRKIT_HAFNIAN_AVX2
struct HafnianAvxDot
{
    template <int Width>
    [[gnu::target("avx2")]]
    HafnianDotPair operator()(const std::uint32_t *row, const std::uint32_t *a,
                              const std::uint32_t *b) const noexcept
    {
        auto left = _mm256_setzero_si256(), right = _mm256_setzero_si256();
        for (int i = 0; i < Width; i += 8)
        {
            const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(row + i));
            const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(a + i));
            const auto z = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(b + i));
            const auto odd = _mm256_srli_epi64(x, 32);
            left = _mm256_add_epi64(left, _mm256_add_epi64(
                _mm256_mul_epu32(x, y), _mm256_mul_epu32(odd, _mm256_srli_epi64(y, 32))));
            right = _mm256_add_epi64(right, _mm256_add_epi64(
                _mm256_mul_epu32(x, z), _mm256_mul_epu32(odd, _mm256_srli_epi64(z, 32))));
        }
        // Each lane has at most ten products of canonical residues.
        alignas(32) std::uint64_t low[4], high[4];
        _mm256_store_si256(reinterpret_cast<__m256i *>(low), left);
        _mm256_store_si256(reinterpret_cast<__m256i *>(high), right);
        return {HafnianReduceFour(low), HafnianReduceFour(high)};
    }
};
#endif

template <int Width, class Dot>
inline void HafnianCycleRows(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                             std::uint32_t *paths, int pivot, int stride, Dot dot)
{
    const int first = 2 * pivot;
    const auto limit = std::uint32_t{1} << pivot;
    const auto &ending = matrix[first + 1];
    const auto row_at = [=](std::uint32_t mask) { return paths + static_cast<std::size_t>(mask) * stride; };

    for (int pair = 0; pair < pivot; ++pair)
    {
        const int next = 2 * pair;
        auto *row = row_at(std::uint32_t{1} << pair);
        row[next] = matrix[first][next + 1];
        row[next + 1] = matrix[first][next];
    }

    // A set bit records both vertices of that fixed pair. The two
    // columns store paths that exit the pair in opposite orientations.
    for (std::uint32_t mask = 1; mask < limit; ++mask)
    {
        const auto *row = row_at(mask);
        std::uint64_t totals[4]{};
        for (auto visited = mask; visited != 0; visited &= visited - 1)
        {
            const auto pair = std::countr_zero(visited);
            const int vertex = 2 * pair;
            const int lane = 2 * (pair & 1);
            totals[lane] += std::uint64_t{row[vertex]} * ending[vertex];
            totals[lane + 1] += std::uint64_t{row[vertex + 1]} * ending[vertex + 1];
        }
        cycles[limit | mask] = HafnianReduceFour(totals);
        for (auto unused = (limit - 1) ^ mask; unused != 0; unused &= unused - 1)
        {
            const auto pair = std::countr_zero(unused);
            const int next = 2 * pair;
            auto *after = row_at(mask | (std::uint32_t{1} << pair));
            const auto ways = dot.template operator()<Width>(row, matrix[next + 1].data(), matrix[next].data());
            after[next] = ways.left;
            after[next + 1] = ways.right;
        }
    }
}

#if SIRKIT_HAFNIAN_AVX2
template <int Width>
[[gnu::target("avx2")]]
inline void HafnianCycleRowsAvx(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                                std::uint32_t *paths, int pivot, int stride)
{
    HafnianCycleRows<Width>(matrix, cycles, paths, pivot, stride, HafnianAvxDot{});
}
#endif

template <int Width>
void HafnianCycleRowsForWidth(const HafnianResidueMatrix &matrix, std::uint32_t *cycles,
                              std::uint32_t *paths, int pivot, int stride, [[maybe_unused]] bool avx)
{
#if SIRKIT_HAFNIAN_AVX2
    if (avx)
    {
        HafnianCycleRowsAvx<Width>(matrix, cycles, paths, pivot, stride);
        return;
    }
#endif
    HafnianCycleRows<Width>(matrix, cycles, paths, pivot, stride, HafnianScalarDot{});
}

inline std::vector<std::uint32_t> HafnianCycleWeights(const HafnianResidueMatrix &matrix, int pairs)
{
    const int stride = ((pairs - 1 + 3) / 4) * 8;
    std::vector<std::uint32_t> cycles(std::size_t{1} << pairs);
    std::vector<std::uint32_t> paths((std::size_t{1} << (pairs - 1)) * stride);
    bool avx = false;
#if SIRKIT_HAFNIAN_AVX2
    avx = __builtin_cpu_supports("avx2");
#endif
    cycles[1] = matrix[0][1];
    for (int pivot = 1; pivot < pairs; ++pivot)
    {
        const int first = pivot * 2;
        cycles[std::size_t{1} << pivot] = matrix[first][first + 1];
        // Only columns present in a mask are written. All other entries
        // stay zero, so the same allocation works for the next pivot.
        switch ((pivot + 3) / 4)
        {
        case 1:
            HafnianCycleRowsForWidth<8>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 2:
            HafnianCycleRowsForWidth<16>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 3:
            HafnianCycleRowsForWidth<24>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        case 4:
            HafnianCycleRowsForWidth<32>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        default:
            HafnianCycleRowsForWidth<40>(matrix, cycles.data(), paths.data(), pivot, stride, avx);
            break;
        }
    }
    return cycles;
}

inline std::uint32_t HafnianAssembleCycles(const std::vector<std::uint32_t> &cycles)
{
    const auto half = cycles.size() / 2;
    const auto without_last = set_series_exp(std::span(cycles).first(half));
    const auto full = cycles.size() - 1;
    std::uint64_t answer = 0;
    // Pick the component containing the last pair and partition the rest.
    // Sixteen products of canonical residues fit in a uint64_t sum.
    for (std::size_t begin = 0; begin < half; begin += 16)
    {
        std::uint64_t sum = 0;
        const auto end = std::min(half, begin + 16);
        for (auto i = begin; i < end; ++i)
        {
            sum += std::uint64_t{without_last[i]} * cycles[full ^ i];
        }
        answer = (answer + sum) % kSetSeriesMod;
    }
    return static_cast<std::uint32_t>(answer);
}

inline std::uint64_t HafnianComponent(const std::array<std::uint64_t, 40> &neighbors,
                                      std::uint64_t remaining) noexcept
{
    auto visit = remaining & (std::uint64_t{0} - remaining);
    std::uint64_t component = 0;
    while (visit != 0)
    {
        const auto vertex = std::countr_zero(visit);
        visit &= visit - 1;
        component |= std::uint64_t{1} << vertex;
        visit |= neighbors[vertex] & remaining & ~component;
    }
    return component;
}

inline std::uint32_t HafnianResidueComponents(const HafnianResidueMatrix &matrix,
                                              const std::array<std::uint64_t, 40> &neighbors, int order)
{
    auto remaining = (std::uint64_t{1} << order) - 1;
    auto component = HafnianComponent(neighbors, remaining);
    if (component == remaining)
    {
        return HafnianAssembleCycles(HafnianCycleWeights(matrix, order / 2));
    }

    std::uint32_t result = 1;
    do
    {
        const auto count = std::popcount(component);
        if (count % 2 != 0)
        {
            return 0;
        }
        std::array<int, 40> vertices{};
        int next = 0;
        for (auto mask = component; mask != 0; mask &= mask - 1)
        {
            vertices[next++] = std::countr_zero(mask);
        }
        HafnianResidueMatrix weights{};
        for (int i = 0; i < count; ++i)
        {
            for (int j = i + 1; j < count; ++j)
            {
                weights[i][j] = weights[j][i] = matrix[vertices[i]][vertices[j]];
            }
        }
        const auto value = HafnianAssembleCycles(HafnianCycleWeights(weights, count / 2));
        result = static_cast<std::uint32_t>(std::uint64_t{result} * value % kSetSeriesMod);
        remaining ^= component;
        component = HafnianComponent(neighbors, remaining);
    } while (remaining != 0);
    return result;
}

template <class T>
void CheckHafnianOrder(const std::vector<std::vector<T>> &matrix)
{
    const auto order = matrix.size();
    if (order > HafnianComputation<T>::kMaxOrder)
    {
        throw std::length_error("hafnian: order exceeds 40");
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &row : matrix)
    {
        if (row.size() != order)
        {
            throw std::invalid_argument("hafnian: expected a square matrix");
        }
    }
#endif
}
} // namespace detail

template <class T>
[[nodiscard]] T hafnian(const std::vector<std::vector<T>> &matrix)
{
    detail::CheckHafnianOrder(matrix);
    const auto order = matrix.size();
    if (order == 0)
    {
        return T{1};
    }
    if (order % 2 != 0)
    {
        return T{};
    }
    return detail::HafnianComputation<T>(matrix).evaluate();
}

[[nodiscard]] inline std::uint32_t hafnian_mod_998244353(const std::vector<std::vector<std::uint32_t>> &matrix)
{
    detail::CheckHafnianOrder(matrix);
    const auto order = matrix.size();
    if (order == 0)
    {
        return 1;
    }
    if (order % 2 != 0)
    {
        return 0;
    }
    detail::HafnianResidueMatrix weights{};
    std::array<std::uint64_t, 40> neighbors{};
    for (std::size_t i = 0; i < order; ++i)
    {
        for (std::size_t j = i + 1; j < order; ++j)
        {
            const auto value = matrix[i][j] % detail::kSetSeriesMod;
            weights[i][j] = weights[j][i] = value;
            const auto adjacent = static_cast<std::uint64_t>(value != 0);
            neighbors[i] |= adjacent << j;
            neighbors[j] |= adjacent << i;
        }
    }
    return detail::HafnianResidueComponents(weights, neighbors, static_cast<int>(order));
}
#endif

#undef SIRKIT_HAFNIAN_AVX2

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

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t order{};
    verify_in >> order;
    std::vector<std::vector<std::uint32_t>> matrix(order, std::vector<std::uint32_t>(order));
    for (auto &row : matrix)
    {
        for (auto &value : row)
        {
            verify_in >> value;
        }
    }
    verify_out << sirkit::hafnian_mod_998244353(matrix) << '\n';
}
