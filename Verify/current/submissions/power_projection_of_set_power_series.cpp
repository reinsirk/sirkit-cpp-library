#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 09b7f66a174817b68dec6cc4bd76da18daf4504846b492d2af30997ead80ca26
// Verify: https://judge.yosupo.jp/problem/power_projection_of_set_power_series
// Submission: https://judge.yosupo.jp/submission/422925

// Library: Math/Set_Series_Composition.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/set_series_composition.md
//
// API一覧
// set_series_compose(polynomial,series): 一変数多項式に集合冪級数を代入し、全ての集合について係数を返す。
// set_series_power_projection(series,weights,count): k=0..count-1のseries^kとweightsの内積を返す。
// seriesは2^n係数、0<=n<=20。weightsはseriesと同じ長さ。法998244353。
// Mは多項式の係数数またはcount。各O((n+1)^2*2^n+(n+1)*M)時間、O((n+1)*2^n+M)領域。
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
#include <utility>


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

#ifndef SIRKIT_SET_SERIES_COMPOSITION_DEFINED
#define SIRKIT_SET_SERIES_COMPOSITION_DEFINED
namespace detail
{
inline std::uint32_t SetCompositionAdd(std::uint32_t a, std::uint32_t b) noexcept
{
    const auto sum = a + b;
    return sum < kSetSeriesMod ? sum : sum - kSetSeriesMod;
}

inline std::uint32_t SetCompositionMul(std::uint32_t a, std::uint32_t b) noexcept
{
    return static_cast<std::uint32_t>(std::uint64_t{a} * b % kSetSeriesMod);
}

inline std::vector<std::uint32_t> SetCompose(std::span<const std::uint32_t> polynomial,
                                             std::span<const std::uint32_t> series)
{
    CheckSetSeriesSize(series.size());
    if (polynomial.empty())
    {
        return std::vector<std::uint32_t>(series.size());
    }
    const auto constant = series.front() % kSetSeriesMod;
    const auto variables = static_cast<std::size_t>(std::countr_zero(series.size()));
    const auto degrees = std::min(variables + 1, polynomial.size());
    std::vector<std::vector<std::uint32_t>> values(degrees, {0}); // Horner法でfと導関数を定数項で評価。
    for (auto term = polynomial.rbegin(); term != polynomial.rend(); ++term)
    {
        for (std::size_t i = degrees - 1; i > 0; --i)
        {
            values[i][0] = SetCompositionAdd(SetCompositionMul(values[i][0], constant),
                                             SetCompositionMul(static_cast<std::uint32_t>(i), values[i - 1][0]));
        }
        values.front().front() = SetCompositionAdd(SetCompositionMul(values.front().front(), constant),
                                                   *term % kSetSeriesMod);
    }
    for (std::size_t length = 1; length < series.size(); length *= 2)
    {
        const auto upper = series.subspan(length, length); // x^2=0ならf(a+xb) = f(a) + xb f'(a)。
        const auto left = static_cast<std::size_t>(std::countr_zero(series.size() / length));
        const auto next_count = std::min(left, degrees);
        for (std::size_t i = 0; i < next_count; ++i)
        {
            if (i + 1 < values.size())
            {
                auto high = SetSubsetProduct(values[i + 1], upper);
                values[i].insert(values[i].end(), high.begin(), high.end());
            }
            else
            {
                values[i].resize(2 * length);
            }
        }
        values.resize(next_count);
    }
    return std::move(values.front());
}

inline std::vector<std::uint32_t> SetProject(std::span<const std::uint32_t> series,
                                             std::span<const std::uint32_t> weights, std::size_t count)
{
    CheckSetSeriesSize(series.size());
    if (series.size() != weights.size())
    {
        throw std::invalid_argument("set_series_power_projection: size mismatch");
    }
    if (count == 0)
    {
        return {};
    }
    std::vector<std::vector<std::uint32_t>> dual(1, std::vector<std::uint32_t>(weights.size()));
    for (std::size_t i = 0; i < weights.size(); ++i)
    {
        dual.front()[i] = weights[i] % kSetSeriesMod;
    }
    for (std::size_t length = series.size() / 2; length != 0; length /= 2)
    {
        const auto limit = std::min(dual.size() + 1, count);
        std::vector<std::vector<std::uint32_t>> reduced(limit, std::vector<std::uint32_t>(length));
        const auto upper = series.subspan(length, length);
        for (std::size_t i = 0; i < dual.size(); ++i)
        {
            for (std::size_t j = 0; j < length; ++j)
            {
                reduced[i][j] = SetCompositionAdd(reduced[i][j], dual[i][j]);
            }
            if (i + 1 < limit)
            {
                std::vector<std::uint32_t> reversed(dual[i].rbegin(), dual[i].rbegin() + length); // 補集合で添字を反転して転置。
                const auto cross = SetSubsetProduct(reversed, upper);
                std::ranges::reverse_copy(cross, reduced[i + 1].begin());
            }
        }
        dual = std::move(reduced);
    }
    const auto constant = series.front() % kSetSeriesMod;
    std::vector<std::uint32_t> powers(count, 1), result(count);
    for (std::size_t i = 1; i < count; ++i)
    {
        powers[i] = SetCompositionMul(powers[i - 1], constant);
    }
    for (std::size_t exponent = 0; exponent < count; ++exponent)
    {
        std::uint32_t falling = 1; // (d/dx)^i x^exponentを定数項で評価し、導関数の計算を転置。
        auto &value = result[exponent];
        for (std::size_t i = 0; i <= std::min(exponent, dual.size() - 1); ++i)
        {
            value = SetCompositionAdd(value, SetCompositionMul(dual[i][0],
                                                               SetCompositionMul(falling, powers[exponent - i])));
            falling = SetCompositionMul(falling, static_cast<std::uint32_t>((exponent - i) % kSetSeriesMod));
        }
    }
    return result;
}
}

inline std::vector<std::uint32_t> set_series_compose(std::span<const std::uint32_t> polynomial,
                                                     std::span<const std::uint32_t> series)
{
    return detail::SetCompose(polynomial, series);
}

inline std::vector<std::uint32_t> set_series_power_projection(std::span<const std::uint32_t> series,
                                                              std::span<const std::uint32_t> weights,
                                                              std::size_t count)
{
    return detail::SetProject(series, weights, count);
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

#include <cstddef>
#include <cstdint>
#include <vector>

int main()
{
    std::size_t variables{}, count{};
    verify_in >> variables >> count;
    std::vector<std::uint32_t> series(std::size_t{1} << variables), weights(series.size());
    for (auto &coefficient : series)
    {
        verify_in >> coefficient;
    }
    for (auto &weight : weights)
    {
        verify_in >> weight;
    }
    const auto projected = sirkit::set_series_power_projection(series, weights, count);
    for (std::size_t i = 0; i < projected.size(); ++i)
    {
        if (i != 0)
        {
            verify_out << ' ';
        }
        verify_out << projected[i];
    }
    verify_out << '\n';
}
