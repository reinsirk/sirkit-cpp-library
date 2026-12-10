// SPDX-License-Identifier: CC0-1.0
// 生成版: MSVC用。
// 生成元: Math/Large_Convolution.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/large_convolution.md
// 参考（Verify問題）: https://judge.yosupo.jp/problem/convolution_mod_large
//
// API一覧
// convolution_mod_large<Mod=998244353,Root=3>(a,b[,transform_length]): 長さを分割し、法Modの畳み込みを返す。
// a,bはuint32_t列で、値はModで正規化。空列を含めば空列。変換長Lの既定はNTT<Mod,Root>::max_length()。
// Lは2以上の対応する2冪。短辺16以下ならO(|a||b|)、定数列との積はO(|a|+|b|)。
// 長さに大きな差がある場合は短辺mに比例する変換長で長い列を分割し、O(n log(m+1))時間。
// 各列をP,Q個のブロックに分けるとO((P+Q)L log L+PQL)時間、O((P+Q)L)領域。
//
// [同梱NTT]
// NTT<Mod=998244353,Root=3>: Mint不要の素数法NTT。3<=Mod<2^31、Rootは最大2冪位数の根を生成する値。
// NTT(): 動的キャッシュなしで生成。コピーはキャッシュを独立に所有し、時間・領域は保持数に比例。
// modulus()/max_length(): 法/対応する最大変換長をO(1)で返す。
// prepare(length): 必要な根を保持。lengthは0または2冪、上限は2^v2(Mod-1)。新規分O(length)時間・保持O(length)。
// transform(a,inverse=false): 正順の係数と正順の周波数を相互変換しvoidを返す。aはuint32_tのvector。
// transformは空または対応する2冪長、各値0..Mod-1が前提。O(n log n)時間、根以外の追加領域O(1)。
// convolution(a,b): 整数vectorを法Modへ正規化し畳み込みを返す。負数/uint64_t最大値も可。空を含めば{}。
// convolution_normalized(a,b): uint32_tの正規化済みvectorを値で受け取り再利用。std::moveで入力領域を譲渡可。
// square(a): 同じ列の畳み込み。大規模では順変換を1回にする。返却値はvector<uint32_t>。
// 畳み込みは短い方32要素以下ならO(nm)、それ以外はL=bit_ceil(n+m-1)としてO(L log L)、追加O(L)。
// NTT経路のLとtransform長は上限以下。長さ・容量の上限検査はSKIP_RUNTIME_CHECKSでも維持。
// ConvolutionMod<Mod,Root>(a,b): 一時NTTを使う簡易版。同じ長さを繰り返すならNTTオブジェクトを再利用する。
// roots_capacity()/clear_cache(): 動的な根のキャッシュの要素数を返す/解放。通常操作は入力不変、transformは例外までの変更が残り得る。
// Mod<2^30では標準C++のMontgomery演算を使用。GCC/Clangの対応x86 CPUではAVX2で8係数ずつ処理する。
// SIRKIT_DISABLE_SIMDで追加の専用命令とCPU判定を除外できる。代替経路も同じAPI・結果を保つ。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_NTT_DETAIL_DEFINED
#define SIRKIT_NTT_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
consteval bool ntt_prime(std::uint32_t n) noexcept {
    if (n < 2 || n % 2 == 0) return n == 2;
    for (std::uint32_t d = 3; d <= n / d; d += 2) if (n % d == 0) return false;
    return true;
}
consteval std::uint32_t ntt_power(std::uint32_t a, std::uint32_t exponent, std::uint32_t mod) noexcept {
    std::uint32_t result = 1;
    for (; exponent != 0; exponent >>= 1) {
        if (exponent & 1) result = static_cast<std::uint32_t>(std::uint64_t{result} * a % mod);
        a = static_cast<std::uint32_t>(std::uint64_t{a} * a % mod);
    }
    return result;
}

inline std::size_t convolution_result_size(std::size_t a, std::size_t b, const char* overflow_message) {
    if (a == 0 || b == 0) return 0;
    if (a - 1 > std::numeric_limits<std::size_t>::max() - b)
        throw std::length_error(overflow_message);
    return a - 1 + b;
}
}
#endif


#ifndef SIRKIT_NTT_DEFINED
#define SIRKIT_NTT_DEFINED
template <std::uint32_t Mod = 998244353, std::uint32_t Root = 3>
class NTT {
    template <unsigned Radix>
    friend class BigInteger;

    static_assert(Mod >= 3 && Mod < (std::uint32_t{1} << 31) && /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ntt_prime(Mod),
                  "NTT modulus must be an odd prime below 2^31");
    static_assert(Root > 0 && Root < Mod, "NTT root outside modulus");
    static constexpr int rank_ = std::countr_zero(Mod - 1);
    static constexpr std::uint32_t highest_root_ = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ntt_power(Root, (Mod - 1) >> rank_, Mod);
    static_assert(/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ntt_power(highest_root_, std::uint32_t{1} << (rank_ - 1), Mod) == Mod - 1,
                  "NTT root has insufficient power-of-two order");
    std::vector<std::uint32_t> roots_;

    static constexpr std::uint32_t multiply(std::uint32_t a, std::uint32_t b) noexcept {
        return static_cast<std::uint32_t>(std::uint64_t{a} * b % Mod);
    }
    static constexpr std::uint32_t add(std::uint32_t a, std::uint32_t b) noexcept {
        const auto sum = a + b;
        return sum >= Mod ? sum - Mod : sum;
    }
    static constexpr std::uint32_t subtract(std::uint32_t a, std::uint32_t b) noexcept {
        return a >= b ? a - b : a + Mod - b;
    }
    static constexpr bool montgomery_ = Mod < (std::uint32_t{1} << 30);
    static constexpr std::uint32_t negative_inverse_ = [] {
        std::uint32_t x=Mod;for(int i=0;i<5;++i)x*=2u-Mod*x;return 0u-x;
    }();
    static constexpr std::uint32_t montgomery_one_ = static_cast<std::uint32_t>((std::uint64_t{1} << 32)%Mod);
    static constexpr std::uint32_t r_squared_ = static_cast<std::uint32_t>(std::uint64_t{montgomery_one_}*montgomery_one_%Mod);
    static constexpr std::array<std::uint32_t, rank_ + 1> stage_roots_ = [] {
        std::array<std::uint32_t, rank_ + 1> table{};
        table[rank_] = highest_root_;
        for (int k = rank_; k >= 2; --k)
            table[k - 1] = static_cast<std::uint32_t>(std::uint64_t{table[k]} * table[k] % Mod);
        if constexpr (montgomery_) {
            for (auto& value : table) {
                const auto product = std::uint64_t{value} * r_squared_;
                const auto q = static_cast<std::uint32_t>(std::uint64_t{static_cast<std::uint32_t>(product)} * negative_inverse_);
                value = static_cast<std::uint32_t>((product + std::uint64_t{q} * Mod) >> 32);
            }
        }
        return table;
    }();
    static constexpr std::uint32_t working_multiply(std::uint32_t a,std::uint32_t b) noexcept {
        if constexpr(montgomery_) {
            // 内部値は2Mod未満。t+qMod<2^63で、還元後も2Mod未満。
            const auto product=std::uint64_t{a}*b;
            const auto q=static_cast<std::uint32_t>(product)*negative_inverse_;
            const auto value=static_cast<std::uint32_t>((product+std::uint64_t{q}*Mod)>>32);
            return value;
        } else return multiply(a,b);
    }
    static constexpr std::uint32_t working_normalize(std::uint32_t value) noexcept {
        if constexpr(montgomery_)return value>=Mod?value-Mod:value;
        else return value;
    }
    static constexpr std::uint32_t working_add(std::uint32_t a,std::uint32_t b) noexcept {
        if constexpr(montgomery_){const auto value=a+b;return value>=2*Mod?value-2*Mod:value;}
        else return add(a,b);
    }
    static constexpr std::uint32_t working_subtract(std::uint32_t a,std::uint32_t b) noexcept {
        if constexpr(montgomery_)return a>=b?a-b:a+2*Mod-b;
        else return subtract(a,b);
    }
    static constexpr std::uint32_t encode(std::uint32_t value) noexcept {
        if constexpr(montgomery_)return working_multiply(value,r_squared_);
        else return value;
    }
    template<bool Encode,bool Check>
    static void bit_reverse_convert(std::vector<std::uint32_t>& a) {
        const auto convert=[](std::uint32_t value) {
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr(Check)if(value>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
            if constexpr(Encode)return encode(value);
            else return working_normalize(working_multiply(value,1));
        };
        a[0]=convert(a[0]);
        for(std::size_t i=1,reverse=0;i<a.size();++i) {
            std::size_t bit=a.size()>>1;
            for(;reverse&bit;bit>>=1)reverse^=bit;
            reverse^=bit;
            if(i<reverse){const auto lo=convert(a[i]),hi=convert(a[reverse]);a[i]=hi;a[reverse]=lo;}
            else if(i==reverse)a[i]=convert(a[i]);
        }
    }
    template <std::integral T>
    static std::uint32_t normalize(T value) noexcept {
        static_assert(sizeof(T) <= sizeof(std::uint64_t));
        if constexpr (std::is_signed_v<T>) {
            const auto remainder = static_cast<std::int64_t>(value) % static_cast<std::int64_t>(Mod);
            return static_cast<std::uint32_t>(remainder < 0 ? remainder + Mod : remainder);
        } else return static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) % Mod);
    }
    static std::size_t result_size(std::size_t a, std::size_t b) {
        return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::convolution_result_size(a, b, "NTT: convolution size overflow");
    }
    static std::size_t transform_size(std::size_t output) {
        if (output > max_length()) throw std::length_error("NTT: transform too long");
        return std::bit_ceil(output);
    }
    static void bit_reverse(std::vector<std::uint32_t>& a) noexcept {
        const std::size_t n = a.size();
        for (std::size_t i = 1, reverse = 0; i < n; ++i) {
            std::size_t bit = n >> 1;
            for (; reverse & bit; bit >>= 1) reverse ^= bit;
            reverse ^= bit;
            if (i < reverse) std::swap(a[i], a[reverse]);
        }
    }


    template <bool Check>
    void forward(std::vector<std::uint32_t>& a) const {
        const std::size_t n = a.size();
        for (std::size_t length = n; length >= 2; length >>= 1) {
            const std::size_t half = length >> 1;
            for (std::size_t block = 0; block < n; block += length)
                for (std::size_t j = 0; j < half; ++j) {
                    auto u = a[block + j], v = a[block + j + half];
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr (Check) if (length == n && (u >= Mod || v >= Mod))
                        throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                    if constexpr(montgomery_)if(length==n){u=encode(u);v=encode(v);}
                    a[block + j] = working_add(u, v);
                    a[block + j + half] = working_multiply(working_subtract(u, v), roots_[half + j]);
                }
        }
    }
    template<bool Check>
    void forward_padded(std::vector<std::uint32_t>& a, [[maybe_unused]] std::size_t input_size) const {
        forward<Check>(a);
    }
    template <bool Check>
    void backward(std::vector<std::uint32_t>& a) const {
        const std::size_t n = a.size();
        for (std::size_t length = 2; length <= n; length <<= 1) {
            const std::size_t half = length >> 1;
            for (std::size_t block = 0; block < n; block += length)
                for (std::size_t j = 0; j < half; ++j) {
                    const auto u = a[block + j], raw = a[block + j + half];
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr (Check) if (length == 2 && (u >= Mod || raw >= Mod))
                        throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                    const auto v = working_multiply(raw, roots_[half + j]);
                    a[block + j] = working_add(u, v);
                    a[block + j + half] = working_subtract(u, v);
                }
        }
        // nはMod-1の約数（変換長は対応する2冪）。
        // d=(Mod-1)/nなら、n*(Mod-d)=(n-1)*Mod+1。
        // よってMod-dがnの逆元になる。
        const auto inverse_n = static_cast<std::uint32_t>(Mod - (Mod - 1) / static_cast<std::uint32_t>(n));
        a[0] = working_normalize(working_multiply(a[0], inverse_n));
        for (std::size_t i = 1; i < n - i; ++i) {
            const auto lo = working_normalize(working_multiply(a[i], inverse_n)), hi = working_normalize(working_multiply(a[n - i], inverse_n));
            a[i] = hi; a[n - i] = lo;
        }
        if (n > 1) a[n / 2] = working_normalize(working_multiply(a[n / 2], inverse_n));
    }

    void multiply_spectra(std::vector<std::uint32_t>& a, const std::vector<std::uint32_t>& b) const {
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = working_multiply(a[i], b[i]);
    }

    template <bool Check>
    std::vector<std::uint32_t> compute(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {
        const std::size_t output = result_size(a.size(), b.size());
        if (output == 0) return {};
        if (std::min(a.size(), b.size()) <= 32) {
            std::vector<std::uint32_t> result(output);
            for (std::size_t i = 0; i < a.size(); ++i) {
#ifndef SKIP_RUNTIME_CHECKS
                if constexpr (Check) if (a[i] >= Mod) throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                for (std::size_t j = 0; j < b.size(); ++j) {
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr (Check) if (i == 0 && b[j] >= Mod)
                        throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                    result[i + j] = add(result[i + j], multiply(a[i], b[j]));
                }
            }
            return result;
        }
        const auto length = transform_size(output);
        prepare(length);
        a.resize(length); b.resize(length);
        forward<Check>(a); forward<Check>(b);
        multiply_spectra(a, b);
        backward<false>(a); a.resize(output);
        return a;
    }

public:
    static constexpr std::uint32_t modulus() noexcept { return Mod; }
    static constexpr std::size_t max_length() noexcept { return std::size_t{1} << rank_; }
    [[nodiscard]] std::size_t roots_capacity() const noexcept { return roots_.size(); }
    void clear_cache() noexcept { std::vector<std::uint32_t>{}.swap(roots_); }
    void prepare(std::size_t length) {
        if (length == 0) return;
        if (!std::has_single_bit(length) || length > max_length())
            throw std::length_error("NTT: length must be a supported power of two");
        if (length <= 1 || length <= roots_.size()) return;
        const std::size_t previous = std::max<std::size_t>(2, roots_.size());
        roots_.resize(length); roots_[1] = encode(1);
        for (std::size_t half = previous; half < length; half <<= 1) {
            const auto step = stage_roots_[std::countr_zero(half) + 1];
            for (std::size_t j = 0; j < half/2; ++j) {
                const auto value=roots_[half/2+j];
                roots_[half+2*j]=value;
                roots_[half+2*j+1]=working_multiply(value,step);
            }
        }
    }
    void transform(std::vector<std::uint32_t>& a, bool inverse = false) {
        if (a.empty()) return;
        prepare(a.size());
        if (a.size() == 1) {
#ifndef SKIP_RUNTIME_CHECKS
            if (a[0] >= Mod) throw std::invalid_argument("NTT: coefficient not normalized");
#endif
            return;
        }
        if constexpr(montgomery_) {
            if(inverse){bit_reverse_convert<true,true>(a);backward<false>(a);}
            else{forward<true>(a);bit_reverse_convert<false,false>(a);}
        }else{
        if (inverse) { bit_reverse(a); backward<true>(a); }
        else { forward<true>(a); bit_reverse(a); }
        }
    }
    template <std::integral T, std::integral U>
    std::vector<std::uint32_t> convolution(const std::vector<T>& a, const std::vector<U>& b) {
        if (a.empty() || b.empty()) return {};
        const auto output = result_size(a.size(), b.size());
        if (std::min(a.size(), b.size()) > 32) (void)transform_size(output);
        std::vector<std::uint32_t> x(a.size()), y(b.size());
        for (std::size_t i = 0; i < a.size(); ++i) x[i] = normalize<T>(a[i]);
        for (std::size_t i = 0; i < b.size(); ++i) y[i] = normalize<U>(b[i]);
        return compute<false>(std::move(x), std::move(y));
    }
    std::vector<std::uint32_t> convolution_normalized(std::vector<std::uint32_t> a,
                                                      std::vector<std::uint32_t> b) {
        return compute<true>(std::move(a), std::move(b));
    }
    template <std::integral T>
    std::vector<std::uint32_t> square(const std::vector<T>& a) {
        if (a.size() <= 32) return convolution(a, a);
        const auto output = result_size(a.size(), a.size()), length = transform_size(output);
        prepare(length);
        std::vector<std::uint32_t> x(length);
        for (std::size_t i = 0; i < a.size(); ++i) x[i] = normalize<T>(a[i]);
        forward<false>(x);
        multiply_spectra(x, x);
        backward<false>(x); x.resize(output);
        return x;
    }
};
#endif

#ifndef SIRKIT_CONVOLUTION_MOD_DEFINED
#define SIRKIT_CONVOLUTION_MOD_DEFINED
template <std::uint32_t Mod = 998244353, std::uint32_t Root = 3, std::integral T, std::integral U>
std::vector<std::uint32_t> ConvolutionMod(const std::vector<T>& a, const std::vector<U>& b) {
    return NTT<Mod, Root>{}.convolution(a, b);
}
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <bit>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstdint>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <span>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <utility>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_LARGE_CONVOLUTION_DEFINED
#define SIRKIT_LARGE_CONVOLUTION_DEFINED
namespace detail
{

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

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
