// SPDX-License-Identifier: CC0-1.0
// 生成版: MSVC用。
// 生成元: Graph/Chromatic_Polynomial.cpp
// 参考（独立集合の分割による彩色数え上げ）: https://epubs.siam.org/doi/10.1137/070683933
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/chromatic_polynomial.md
//
// API一覧
// chromatic_polynomial(n, edges): 無向グラフの彩色多項式を法998244353で返す。定数項からn次の順。
// 同色の頂点を隣接させずにk色で塗る方法の数は、返した多項式のkでの評価値。
// nは0..20。多重辺を許す。自己辺があれば全係数0、頂点がなければ{1}。
// m辺に対してO((n+1)^2*2^n+m)時間・O((n+1)*2^n)領域。
// 同梱の subset_convolution / set_series_exp / set_series_log: 法998244353の集合冪級数演算。
// 長さ2^nの列に対し、時間O((n+1)^2*2^n)・領域O((n+1)*2^n)。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_SET_POWER_SERIES_DEFINED
#define SIRKIT_SET_POWER_SERIES_DEFINED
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
#if defined(SIRKIT_SET_POWER_SERIES_NEON)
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
#if defined(SIRKIT_SET_POWER_SERIES_NEON)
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
#if defined(SIRKIT_SET_POWER_SERIES_NEON)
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

#ifndef SIRKIT_CHROMATIC_POLYNOMIAL_DEFINED
#define SIRKIT_CHROMATIC_POLYNOMIAL_DEFINED

inline std::vector<std::uint32_t> chromatic_polynomial(
    int n, std::span<const std::pair<int, int>> edges)
{
    constexpr int kMaxVertices = 20;
    constexpr auto kMod = detail::kSetSeriesMod;
    if (n < 0 || n > kMaxVertices)
    {
        throw std::length_error("chromatic_polynomial: vertex count must be in [0,20]");
    }
    using Mask = std::uint32_t;
    std::array<Mask, kMaxVertices> adjacent{};
    bool has_loop = false;
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("chromatic_polynomial: vertex out of range");
        }
#endif
        has_loop |= u == v;
        adjacent[u] |= Mask{1} << v;
        adjacent[v] |= Mask{1} << u;
    }
    if (has_loop)
    {
        return std::vector<std::uint32_t>(n + 1);
    }
    if (n == 0)
    {
        return {1};
    }

    const Mask count = Mask{1} << n;
    std::vector<unsigned char> independent(count);
    independent[0] = 1;
    for (Mask mask = 1; mask < count; ++mask)
    {
        const Mask rest = mask & (mask - 1);
        independent[mask] = independent[rest] & ((adjacent[std::countr_zero(mask)] & rest) == 0);
    }

    std::vector<std::uint32_t> partitions(n + 1);
    // 最小頂点を含む独立集合を1色塗る。最初の遷移は残りが全頂点の1状態だけ。
    std::vector<std::uint32_t> remaining(count / 2);
    const auto high_bits = static_cast<Mask>(remaining.size()) - 1;
    for (Mask mask = 0; mask < remaining.size(); ++mask)
    {
        remaining[mask] = independent[2 * (high_bits ^ mask) + 1];
    }
    for (int colors = 1; colors < n; ++colors)
    {
        partitions[colors] = remaining[0];
        // 残りの最小頂点eで分け、eを次の独立集合に入れる。
        // 補集合を取った残り配列との畳み込みで、遷移先Tを含む状態から寄与を集める。
        std::vector<std::uint32_t> next(remaining.size() / 2);
        std::vector<std::uint32_t> eligible(next.size()), reversed(next.size());
        for (int e = colors; e < n; ++e)
        {
            const int shift = e - colors;
            const auto length = next.size() >> shift;
            const auto full = length - 1;
            for (std::size_t mask = 0; mask < length; ++mask)
            {
                eligible[mask] = independent[(2 * mask + 1) << e];
                reversed[full ^ mask] = remaining[(2 * mask + 1) << shift];
            }
            const auto product = subset_convolution(std::span(eligible).first(length),
                                                    std::span(reversed).first(length));
            for (std::size_t mask = 0; mask < length; ++mask)
            {
                auto &value = next[mask << shift];
                const auto sum = value + product[full ^ mask];
                value = sum >= kMod ? sum - kMod : sum;
            }
        }
        remaining = std::move(next);
    }
    partitions[n] = remaining[0];

    // k個の色クラスに色を割り当てる係数はx(x-1)...(x-k+1)。入れ子にして展開する。
    std::vector<std::uint32_t> coefficients(n + 1);
    coefficients[0] = partitions[n];
    const auto subtract_scaled = [](std::uint32_t a, std::uint32_t b, int scale) {
        return static_cast<std::uint32_t>((a + kMod - std::uint64_t{b} * scale % kMod) % kMod);
    };
    for (int k = n - 1; k >= 0; --k)
    {
        for (int degree = n - k; degree > 0; --degree)
        {
            coefficients[degree] = subtract_scaled(coefficients[degree - 1], coefficients[degree], k);
        }
        coefficients[0] = subtract_scaled(partitions[k], coefficients[0], k);
    }
    return coefficients;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
