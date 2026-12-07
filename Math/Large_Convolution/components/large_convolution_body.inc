#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_LARGE_CONVOLUTION_DEFINED
#define SIRKIT_LARGE_CONVOLUTION_DEFINED
namespace detail
{
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
template <std::uint32_t Mod, std::uint32_t Root>
class LargeConvolutionCrt
{
    // Split X^(8L)-1 into factors X^8-y by evaluating at L-th roots y.
    // Matching forward and inverse traversal keeps each subtree contiguous.
    using V = __m256i;
    struct Factor
    {
        std::uint32_t value, quotient;
    };
    std::vector<std::uint32_t> powers_;
    std::size_t length_;
    std::uint32_t inverse_length_;

    static std::uint32_t mul(std::uint32_t a, std::uint32_t b)
    {
        return static_cast<std::uint32_t>(std::uint64_t{a} * b % Mod);
    }
    static Factor factor(std::uint32_t value)
    {
        return {value, static_cast<std::uint32_t>((std::uint64_t{value} << 32) / Mod)};
    }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V broadcast(std::uint32_t v) { return _mm256_set1_epi32(static_cast<int>(v)); }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V load(const std::uint32_t *p) { return _mm256_loadu_si256(reinterpret_cast<const V *>(p)); }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline void store(std::uint32_t *p, V v) { _mm256_storeu_si256(reinterpret_cast<V *>(p), v); }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V add(V a, V b)
    {
        const auto v = _mm256_add_epi32(a,b);
        return _mm256_min_epu32(v,_mm256_sub_epi32(v,broadcast(2 * Mod)));
    }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V subtract(V a, V b)
    {
        const auto v = _mm256_sub_epi32(a,b);
        return _mm256_min_epu32(v,_mm256_add_epi32(v,broadcast(2 * Mod)));
    }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V multiply(V values, V weight, V quotient)
    {
        const auto even = _mm256_srli_epi64(_mm256_mul_epu32(values, quotient), 32);
        const auto odd = _mm256_mul_epu32(_mm256_srli_epi64(values,32), _mm256_srli_epi64(quotient,32));
        const auto q = _mm256_blend_epi32(even,odd,0xaa);
        return _mm256_sub_epi32(_mm256_mullo_epi32(values,weight),_mm256_mullo_epi32(q,broadcast(Mod)));
    }
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V multiply(V values, Factor weight)
    {
        return multiply(values,broadcast(weight.value),broadcast(weight.quotient));
    }

    std::uint32_t power(std::size_t i) const
    {
        return i >= powers_.size() ? Mod-powers_[i-length_/2] : powers_[i];
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V montgomery_four(V x)
    {
        constexpr std::uint32_t inverse = [] {
            auto v = Mod;
            for (int i = 0; i < 5; ++i) v *= 2 - Mod * v;
            return 0u - v;
        }();
        const auto q = _mm256_mul_epu32(x, broadcast(inverse));
        return _mm256_add_epi64(x, _mm256_mul_epu32(q, broadcast(Mod)));
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V canonical(V v)
    {
        return _mm256_min_epu32(v, _mm256_sub_epi32(v, broadcast(Mod)));
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V residue_pair(V even, V odd)
    {
        const auto a = _mm256_srli_epi64(montgomery_four(even),32);
        const auto b = montgomery_four(odd);
        return _mm256_blend_epi32(a,b,0xaa);
    }

    struct ProductAccumulators { V even, odd; };

    template <int Begin, int End>
    [[gnu::always_inline, gnu::target("avx2")]]
    static inline ProductAccumulators window_products(const std::uint32_t *window, V right)
    {
        const auto values = load(window + 8 - Begin);
        const auto weight = _mm256_permutevar8x32_epi32(right, broadcast(Begin));
        auto even = _mm256_mul_epu32(values,weight);
        auto odd = _mm256_mul_epu32(_mm256_srli_epi64(values,32),weight);
        if constexpr (Begin + 1 < End)
        {
            const auto next = window_products<Begin+1,End>(window,right);
            even = _mm256_add_epi64(even,next.even);
            odd = _mm256_add_epi64(odd,next.odd);
        }
        return {even,odd};
    }

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline V cyclic_product(V left, V right, Factor y)
    {
        // Each output lane uses a shifted window. Terms that wrap above
        // degree 7 pick up one factor of y. Four products fit in Mod*2^32.
        alignas(32) std::uint32_t window[16];
        store(window,canonical(multiply(left,y)));
        store(window+8,canonical(left));
        right = canonical(right);
        const auto lo = window_products<0,4>(window,right);
        const auto hi = window_products<4,8>(window,right);
        return add(residue_pair(lo.even,lo.odd),residue_pair(hi.even,hi.odd));
    }

    [[gnu::target("avx2")]]
    void visit_pair(std::uint32_t *a, const std::uint32_t *b, std::size_t residue)
    {
        const auto y = factor(power(residue));
        const auto negative_y = Factor{Mod-y.value, ~y.quotient};
        const auto inverse_y = factor(power((length_-residue)&(length_-1)));
        const auto a0=load(a), a1=multiply(load(a+8),y);
        const auto b0=load(b), b1=multiply(load(b+8),y);
        const auto x=cyclic_product(add(a0,a1),add(b0,b1),y);
        const auto z=cyclic_product(subtract(a0,a1),subtract(b0,b1),negative_y);
        store(a,add(x,z));
        store(a+8,multiply(subtract(x,z),inverse_y));
    }

    [[gnu::target("avx2")]]
    static void split_four(std::uint32_t *a, std::size_t width, Factor f1, Factor f2, Factor f3, Factor imaginary)
    {
        for (std::size_t i = 0; i < width; i += 8)
        {
            const auto x0 = load(a+i);
            const auto x1 = multiply(load(a+width+i),f1);
            const auto x2 = multiply(load(a+2*width+i),f2);
            const auto x3 = multiply(load(a+3*width+i),f3);
            const auto even = add(x0,x2), odd = add(x1,x3);
            const auto diff_even = subtract(x0,x2), diff_odd = multiply(subtract(x1,x3),imaginary);
            store(a+i,add(even,odd));
            store(a+width+i,subtract(even,odd));
            store(a+2*width+i,add(diff_even,diff_odd));
            store(a+3*width+i,subtract(diff_even,diff_odd));
        }
    }

    [[gnu::target("avx2")]]
    static void join_four(std::uint32_t *a, std::size_t width, Factor f1, Factor f2, Factor f3, Factor imaginary)
    {
        for (std::size_t i = 0; i < width; i += 8)
        {
            const auto x0 = load(a+i), x1 = load(a+width+i), x2 = load(a+2*width+i), x3 = load(a+3*width+i);
            const auto s0 = add(x0,x1), s1 = add(x2,x3);
            const auto d0 = subtract(x0,x1), d1 = multiply(subtract(x2,x3),imaginary);
            store(a+i,add(s0,s1));
            store(a+width+i,multiply(add(d0,d1),f1));
            store(a+2*width+i,multiply(subtract(s0,s1),f2));
            store(a+3*width+i,multiply(subtract(d0,d1),f3));
        }
    }


    struct Tile { V first, second, third, fourth; };

    [[gnu::always_inline, gnu::target("avx2")]]
    static inline Tile forward_tile(const std::uint32_t *a, Factor f1, Factor f2,
                                    Factor f3, Factor imaginary)
    {
        const auto x0 = load(a);
        const auto x1 = multiply(load(a+8),f1);
        const auto x2 = multiply(load(a+16),f2);
        const auto x3 = multiply(load(a+24),f3);
        const auto even = add(x0,x2), odd = add(x1,x3);
        const auto diff_even = subtract(x0,x2);
        const auto diff_odd = multiply(subtract(x1,x3),imaginary);
        return {add(even,odd), subtract(even,odd), add(diff_even,diff_odd), subtract(diff_even,diff_odd)};
    }

    [[gnu::target("avx2")]]
    void visit_quad(std::uint32_t *a, const std::uint32_t *b, std::size_t residue)
    {
        const auto f1 = factor(power(residue)), f2 = factor(power(2*residue));
        const auto f3 = factor(power(3*residue)), i = factor(powers_[length_/4]);
        const auto left = forward_tile(a,f1,f2,f3,i), right = forward_tile(b,f1,f2,f3,i);
        const auto z = factor(power(residue+length_/4));
        const auto p0 = cyclic_product(left.first,right.first,f1);
        const auto p1 = cyclic_product(left.second,right.second,{Mod-f1.value,~f1.quotient});
        const auto p2 = cyclic_product(left.third,right.third,z);
        const auto p3 = cyclic_product(left.fourth,right.fourth,{Mod-z.value,~z.quotient});
        const auto s0 = add(p0,p1), s1 = add(p2,p3);
        const auto d0 = subtract(p0,p1), d1 = multiply(subtract(p2,p3),Factor{Mod-i.value,~i.quotient});
        const auto inverse = (length_-residue) & (length_-1);
        store(a,add(s0,s1));
        store(a+8,multiply(add(d0,d1),factor(power(inverse))));
        store(a+16,multiply(subtract(s0,s1),factor(power((2*inverse)&(length_-1)))));
        store(a+24,multiply(subtract(d0,d1),factor(power((3*inverse)&(length_-1)))));
    }
    [[gnu::target("avx2")]]
    void visit_four(std::uint32_t *a,std::uint32_t *b,std::size_t groups,std::size_t residue)
    {
        const auto quarter = groups/4;
        const auto width = quarter * 8;
        if (groups == 4)
        {
            visit_quad(a,b,residue);
            return;
        }
        if (groups == 2)
        {
            visit_pair(a,b,residue);
            return;
        }
        const auto exponent = residue * quarter;
        const auto f1=factor(power(exponent)), f2=factor(power(2*exponent)), f3=factor(power(3*exponent));
        const auto imaginary=factor(powers_[length_/4]);
        split_four(a,width,f1,f2,f3,imaginary);
        split_four(b,width,f1,f2,f3,imaginary);
        const auto step=length_/groups;
        visit_four(a,b,quarter,residue);
        visit_four(a+width,b+width,quarter,residue+2*step);
        visit_four(a+2*width,b+2*width,quarter,residue+step);
        visit_four(a+3*width,b+3*width,quarter,residue+3*step);
        const auto inv1=factor(exponent==0 ? 1 : power(length_-exponent));
        const auto inv2=factor(exponent==0 ? 1 : power(length_-2*exponent));
        const auto inv3=factor(exponent==0 ? 1 : power(length_-3*exponent));
        join_four(a,width,inv1,inv2,inv3,factor(Mod-imaginary.value));
    }

public:
    explicit LargeConvolutionCrt(std::size_t length)
        : powers_(length/2+1), length_(length),
          inverse_length_(static_cast<std::uint32_t>(Mod-(Mod-1)/length))
    {
        constexpr auto max_length = NTT<Mod, Root>::max_length();
        auto omega = ntt_power(Root, (Mod-1)/max_length, Mod);
        for (auto size = max_length; size > length; size /= 2) omega = mul(omega,omega);
        powers_[0]=1;
        for (std::size_t i=1;i<powers_.size();++i)
        {
            powers_[i]=mul(powers_[i-1],omega);
        }
    }

    [[gnu::target("avx2")]]
    std::vector<std::uint32_t> multiply_polynomials(std::span<const std::uint32_t> a,
                                               std::span<const std::uint32_t> b, std::size_t output)
    {
        std::vector<std::uint32_t> left(length_ * 8), right(length_ * 8);
        for (std::size_t i=0;i<a.size();++i) left[i]=a[i]%Mod;
        for (std::size_t i=0;i<b.size();++i) right[i]=b[i]%Mod;
        visit_four(left.data(),right.data(),length_,0);
        constexpr auto r = (std::uint64_t{1}<<32)%Mod;
        // Undo the unnormalized inverse transform and the Montgomery
        // factor introduced by each short product.
        const auto f = factor(mul(inverse_length_, r));
        for (std::size_t i=0;i<left.size();i+=8)
        {
            const auto v = multiply(load(left.data()+i),f);
            store(left.data()+i,_mm256_min_epu32(v,_mm256_sub_epi32(v,broadcast(Mod))));
        }
        left.resize(output);
        return left;
    }
};

inline bool LargeConvolutionDenseBlocks(std::span<const std::uint32_t> values, std::size_t block)
{
    while (!values.empty())
    {
        const auto width = std::min(values.size(), block);
        if (std::ranges::all_of(values.first(width), [](std::uint32_t coefficient)
                                {
                                    return coefficient == 0;
                                }))
        {
            return false;
        }
        values = values.subspan(width);
    }
    return true;
}
#endif

template <std::uint32_t Mod, std::uint32_t Root>
auto LargeConvolutionSpectra(std::span<const std::uint32_t> input, std::size_t block, std::size_t length,
                             NTT<Mod, Root> &transform)
{
    using Block = std::vector<std::uint32_t>;
    std::vector<Block> spectra;
    spectra.reserve((input.size() - 1) / block + 1);
    while (!input.empty())
    {
        const auto width = std::min(input.size(), block);
        auto part = input.first(width);
        input = input.subspan(width);
        Block spectrum;
        if (std::ranges::any_of(part, [](std::uint32_t coefficient)
                                {
                                    return coefficient != 0;
                                }))
        {
            spectrum.resize(length);
            for (std::size_t i = 0; i < width; ++i)
            {
                spectrum[i] = part[i] % Mod;
            }
            transform.transform(spectrum);
        }
        spectra.push_back(std::move(spectrum));
    }
    return spectra;
}

template <std::uint32_t Mod>
void LargeConvolutionDiagonal(std::span<std::uint32_t> frequencies,
                              const std::vector<std::pair<const std::uint32_t *, const std::uint32_t *>> &terms) noexcept
{
    constexpr auto kMaxProduct = std::uint64_t{Mod - 1} * (Mod - 1);
    constexpr auto kMaxTerms = (std::numeric_limits<std::uint64_t>::max() - (Mod - 1)) / kMaxProduct;
    auto pairs = std::span(terms);
    std::ranges::fill(frequencies, 0);
    while (!pairs.empty())
    {
        const auto count = static_cast<std::size_t>(std::min(kMaxTerms, std::uint64_t{pairs.size()}));
        const auto chunk = pairs.first(count);
        pairs = pairs.subspan(count);
        for (std::size_t k = 0; k < frequencies.size(); ++k)
        {
            std::uint64_t sum = frequencies[k];
            for (const auto &[left, right] : chunk)
            {
                sum += std::uint64_t{left[k]} * right[k];
            }
            frequencies[k] = static_cast<std::uint32_t>(sum % Mod);
        }
    }
}

template <std::uint32_t Mod>
std::vector<std::uint32_t> LargeConvolutionNaive(std::span<const std::uint32_t> left,
                                                 std::span<const std::uint32_t> right, std::size_t size)
{
    if (right.size() < left.size())
    {
        std::swap(left, right);
    }
    std::vector<std::uint32_t> result(size);
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        const std::uint64_t coefficient = left[i] % Mod;
        if (coefficient == 0)
        {
            continue;
        }
        for (std::size_t j = 0; j < right.size(); ++j)
        {
            result[i + j] = static_cast<std::uint32_t>((result[i + j] + coefficient * right[j]) % Mod);
        }
    }
    return result;
}

inline bool LargeConvolutionIsConstant(std::span<const std::uint32_t> values)
{
    return std::ranges::all_of(values.subspan(1), [first = values.front()](auto value) { return value == first; });
}

template <std::uint32_t Mod>
std::vector<std::uint32_t> LargeConvolutionConstant(std::span<const std::uint32_t> values, std::size_t width,
                                                     std::uint32_t scale, std::size_t output)
{
    std::vector<std::uint32_t> result(output);
    scale %= Mod;
    if (scale == 0)
    {
        return result;
    }
    if (LargeConvolutionIsConstant(values))
    {
        const auto shorter = std::min(values.size(), width);
        const auto longer = std::max(values.size(), width);
        const auto step = static_cast<std::uint32_t>(std::uint64_t{scale} * values.front() % Mod);
        std::uint32_t current = 0;
        for (std::size_t i = 0; i < shorter; ++i)
        {
            current += step;
            current = std::min(current, current - Mod);
            result[i] = current;
        }
        std::fill(result.begin() + shorter, result.begin() + longer, current);
        std::reverse_copy(result.begin(), result.begin() + shorter - 1, result.begin() + longer);
        return result;
    }

    std::uint32_t window = 0;
    for (std::size_t i = 0; i < output; ++i)
    {
        if (i < values.size())
        {
            window += values[i] % Mod;
            window = std::min(window, window - Mod);
        }
        if (i >= width)
        {
            window += Mod - values[i - width] % Mod;
            window = std::min(window, window - Mod);
        }
        result[i] = static_cast<std::uint32_t>(std::uint64_t{scale} * window % Mod);
    }
    return result;
}

template <std::uint32_t Mod, std::uint32_t Root>
std::vector<std::uint32_t> LargeConvolutionOverlap(std::span<const std::uint32_t> narrow,
                                                 std::span<const std::uint32_t> wide,
                                                 std::size_t size, std::size_t length, NTT<Mod, Root> &transform)
{
    const auto block = length - narrow.size() + 1;
    std::vector<std::uint32_t> result(size), fixed(narrow.size()), chunk;
    chunk.reserve(length);
    std::ranges::transform(narrow, fixed.begin(), [](auto coefficient) { return coefficient % Mod; });
    for (std::size_t offset = 0; offset < wide.size();)
    {
        const auto part = wide.subspan(offset, std::min(block, wide.size() - offset));
        chunk.resize(part.size());
        std::uint32_t nonzero = 0;
        for (std::size_t i = 0; i < part.size(); ++i)
        {
            chunk[i] = part[i] % Mod;
            nonzero |= chunk[i];
        }
        if (nonzero != 0)
        {
            chunk = transform.convolution_normalized(std::move(chunk), fixed);
            for (std::size_t i = 0; i < chunk.size(); ++i)
            {
                const auto sum = result[offset + i] + chunk[i];
                result[offset + i] = std::min(sum, sum - Mod);
            }
        }
        offset += part.size();
    }
    return result;
}

template <std::uint32_t Mod, std::uint32_t Root>
std::vector<std::uint32_t> LargeConvolutionMod(std::span<const std::uint32_t> left,
                                               std::span<const std::uint32_t> right, std::size_t transform_length)
{
    NTT<Mod, Root> transform;
    const auto size = convolution_result_size(left.size(), right.size(), "convolution_mod_large: result size overflow");
    if (size == 0)
    {
        return {};
    }
    const auto length = transform_length;
    if (!std::has_single_bit(length) || length < 2 || length > transform.max_length())
    {
        throw std::invalid_argument("convolution_mod_large: invalid transform length");
    }
    const auto shorter = std::min(left.size(), right.size());
    if (shorter <= 16)
    {
        return LargeConvolutionNaive<Mod>(left, right, size);
    }
    if (LargeConvolutionIsConstant(left))
    {
        return LargeConvolutionConstant<Mod>(right, left.size(), left.front(), size);
    }
    if (LargeConvolutionIsConstant(right))
    {
        return LargeConvolutionConstant<Mod>(left, right.size(), right.front(), size);
    }
    const auto longer = std::max(left.size(), right.size());
    if (shorter > 32 && shorter <= length / 16 && longer / shorter >= 64)
    {
        const auto block_length = std::bit_ceil(8 * shorter);
        return left.size() < right.size()
            ? LargeConvolutionOverlap<Mod, Root>(left, right, size, block_length, transform)
            : LargeConvolutionOverlap<Mod, Root>(right, left, size, block_length, transform);
    }
    if (size <= length)
    {
        return transform.convolution(std::vector<std::uint32_t>(left.begin(), left.end()),
                                     std::vector<std::uint32_t>(right.begin(), right.end()));
    }
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__x86_64__) || defined(__i386__))
    if constexpr (Mod < (std::uint32_t{1} << 30))
    {
        const auto blocks = (size - 1) / length + 1;
        if (length >= 64 && shorter > length / 2 && blocks <= 4 && ntt_avx2_available() &&
            LargeConvolutionDenseBlocks(left, length / 2) && LargeConvolutionDenseBlocks(right, length / 2))
        {
            const auto roots = blocks == 2 ? length / 4 : length / 2;
            return LargeConvolutionCrt<Mod, Root>(roots).multiply_polynomials(left, right, size);
        }
    }
#endif
    const auto block = shorter <= length / 2 ? length - shorter + 1 : length / 2;
    const auto left_spectra = LargeConvolutionSpectra(left, block, length, transform);
    const auto right_spectra = LargeConvolutionSpectra(right, block, length, transform);
    std::vector<std::uint32_t> result(size), frequencies(length);
    std::vector<std::pair<const std::uint32_t *, const std::uint32_t *>> terms;
    terms.reserve(std::min(left_spectra.size(), right_spectra.size()));
    for (std::size_t stride = 0; stride < left_spectra.size() + right_spectra.size() - 1; ++stride)
    {
        const auto begin = stride < right_spectra.size() ? 0 : stride - right_spectra.size() + 1;
        const auto end = std::min(stride + 1, left_spectra.size());
        terms.clear();
        for (std::size_t i = begin; i < end; ++i)
        {
            const auto &a = left_spectra[i];
            const auto &b = right_spectra[stride - i];
            if (!a.empty() && !b.empty())
            {
                terms.emplace_back(a.data(), b.data());
            }
        }
        if (terms.empty())
        {
            continue;
        }
        LargeConvolutionDiagonal<Mod>(frequencies, terms);
        transform.transform(frequencies, true);
        const auto offset = stride * block;
        const auto count = std::min(length, size - offset);
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto sum = result[offset + i] + frequencies[i];
            result[offset + i] = sum >= Mod ? sum - Mod : sum;
        }
    }
    return result;
}
}

template <std::uint32_t Mod = 998244353, std::uint32_t Root = 3>
std::vector<std::uint32_t> convolution_mod_large(std::span<const std::uint32_t> a,
                                                 std::span<const std::uint32_t> b,
                                                 std::size_t transform_length = NTT<Mod, Root>::max_length())
{
    return detail::LargeConvolutionMod<Mod, Root>(a, b, transform_length);
}
#endif
