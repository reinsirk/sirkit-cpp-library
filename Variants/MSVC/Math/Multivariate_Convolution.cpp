// SPDX-License-Identifier: CC0-1.0
// 生成版: MSVC用。
// 生成元: Math/Multivariate_Convolution.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/multivariate_convolution.md
//
// API一覧
// multivariate_convolution(dimensions,a,b): 係数列を998244353で畳み込み、各変数で次数上限を超える項を除く。
// dimensions[i]は保持する次数の数。すべて正で、積n≤2^18。1次元目が添字の下位桁。
// a,bは長さnのuint32_t列。dimensionsが空ならn=1の定数積。長さ1の軸は計算から除く。
// 幅2以上の軸数dを1以上に切り上げ、軸数kとしてO(k+d*n*(d+log(n+1)))時間・O(d*n)領域。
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
#include <array>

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

#ifndef SIRKIT_MULTIVARIATE_CONVOLUTION_DEFINED
#define SIRKIT_MULTIVARIATE_CONVOLUTION_DEFINED
namespace detail
{
class MultivariateProduct
{
    using Word = std::uint32_t;
    using Wide = std::uint64_t;
    using Input = std::span<const Word>;
    using Shape = std::span<const int>;
    using Buffer = std::vector<Word>;
    static constexpr Word kMod = NTT<>::modulus();
    static constexpr int kMaxAxes = 18;

    // 各軸の幅を 2d-1 に広げれば、次数を足しても繰り上がらない。
    static Buffer Packed(Shape dims, Input a, Input b)
    {
        std::vector<int> index(a.size());
        int stride = 1, space = 1;
        for (const int d : dims)
        {
            for (int j = 1; j < d; ++j)
            {
                for (int i = 0; i < stride; ++i)
                {
                    index[j * stride + i] = j * space + index[i];
                }
            }
            stride *= d;
            space *= 2 * d - 1;
        }
        Buffer x(index.back() + 1), y(x.size());
        for (int i = 0; i < stride; ++i)
        {
            x[index[i]] = a[i] % kMod;
            y[index[i]] = b[i] % kMod;
        }
        auto product = NTT<>{}.convolution_normalized(std::move(x), std::move(y));
        Buffer result(a.size());
        for (int i = 0; i < stride; ++i)
        {
            result[i] = product[index[i]];
        }
        return result;
    }

    template <bool Subtract>
    static void Combine(Word *to, const Word *from, int count)
    {
        const auto combine = [](Word x, Word y)
        {
            const Word value = Subtract ? x - y : x + y;
            return std::min(value, Subtract ? value + kMod : value - kMod);
        };
        int i = 0;
        // 行同士の演算を8個ずつまとめ、自動ベクトル化できる形にする。
        for (; i + 8 <= count; i += 8)
        {
            Word lane[8];
            for (int j = 0; j < 8; ++j)
            {
                lane[j] = combine(to[i + j], from[i + j]);
            }
            std::copy_n(lane, 8, to + i);
        }
        for (; i < count; ++i)
        {
            to[i] = combine(to[i], from[i]);
        }
    }

    // 二項変換。各軸で隣り合う行の加算を繰り返し、逆変換では逆順に引く。
    // 軸同士は可換。stride を渡すと同じ更新を受ける連続部分をまとめて扱える。
    template <bool Inverse, class Step>
    static void Pascal(Shape dims, int size, int stride, Step step)
    {
        for (const int d : dims)
        {
            for (int base = 0; base < size; base += stride * d)
            {
                for (int turn = 1; turn < d; ++turn)
                {
                    const int first = Inverse ? d - turn : turn;
                    for (int j = first; j < d; ++j)
                    {
                        const int digit = Inverse ? j : d - 1 - (j - first);
                        step(base + digit * stride, stride);
                    }
                }
            }
            stride *= d;
        }
    }

    // 総次数 r 未満は逆変換に不要。高次側から上書きすれば入力が残る。
    static void MultiplyRanks(Word *x, const Word *y, int r, int total)
    {
        for (int k = std::min(2 * r, total); k >= r; --k)
        {
            Wide sum = 0;
            int j = 0;
            // (mod-1) + 18*(mod-1)^2 は uint64_t に収まる。
            for (; j + 18 <= 2 * r - k; j += 18)
            {
                for (int z = 0; z < 18; ++z)
                {
                    sum += Wide{x[r - j - z]} * y[k - r + j + z];
                }
                sum %= kMod;
            }
            for (; j <= 2 * r - k; ++j)
            {
                sum += Wide{x[r - j]} * y[k - r + j];
            }
            x[k] = static_cast<Word>(sum % kMod);
        }
    }

    static Buffer Ranked(Shape dims, Input a, Input b, int total)
    {
        const int n = static_cast<int>(a.size());
        Buffer factorial(total + 1), inverse_factorial(total + 1), inverse(total + 1);
        factorial[0] = inverse_factorial[0] = inverse[1] = 1;
        for (Word i = 1; i <= static_cast<Word>(total); ++i)
        {
            if (i > 1)
            {
                inverse[i] = kMod - Wide{kMod / i} * inverse[kMod % i] % kMod;
            }
            factorial[i] = Wide{factorial[i - 1]} * i % kMod;
            inverse_factorial[i] = Wide{inverse_factorial[i - 1]} * inverse[i] % kMod;
        }

        // 多重指数 s の総次数と各桁の階乗の積 s!、1/s! を求める。
        Buffer scale(n), normalization(n);
        std::vector<int> degree(n);
        scale[0] = normalization[0] = 1;
        int stride = 1;
        for (const int d : dims)
        {
            for (int j = 1; j < d; ++j)
            {
                for (int k = 0; k < stride; ++k)
                {
                    scale[j * stride + k] = Wide{scale[k]} * factorial[j] % kMod;
                    normalization[j * stride + k] = Wide{normalization[k]} * inverse_factorial[j] % kMod;
                    degree[j * stride + k] = degree[k] + j;
                }
            }
            stride *= d;
        }

        // 下位軸は小さい作業領域で処理する。上位の添字の総次数が h なら
        // 順変換で保持するのは上位次数 h,h-1,...,0 の h+1 段だけ。
        int block = 1, split = 0, low_degree = 0;
        while (split < static_cast<int>(dims.size()) && block * dims[split] <= 128)
        {
            block *= dims[split];
            low_degree += dims[split] - 1;
            ++split;
        }
        const auto upper = dims.subspan(split);
        const auto lower = dims.first(split);
        const int rows = n / block;
        std::vector<int> offset(rows + 1);
        for (int i = 0; i < rows; ++i)
        {
            offset[i + 1] = offset[i] + (degree[i * block] + 1) * block;
        }
        Buffer x(offset[rows]), y(offset[rows]);
        for (int i = 0; i < rows; ++i)
        {
            for (int j = 0; j < block; ++j)
            {
                const int t = i * block + j;
                x[offset[i] + j] = Wide{a[t]} * scale[t] % kMod;
                y[offset[i] + j] = Wide{b[t]} * scale[t] % kMod;
            }
        }
        Pascal<false>(upper, rows, 1, [&](int start, int step)
        {
            for (int i = start; i < start + step; ++i)
            {
                const int count = offset[i + 1] - offset[i] - block;
                Combine<false>(x.data() + offset[i] + block, x.data() + offset[i - step], count);
                Combine<false>(y.data() + offset[i] + block, y.data() + offset[i - step], count);
            }
        });

        const int width = (total + 8) & ~7;
        Buffer left(width * block), right(left.size()), output(x.size());
        for (int row = 0; row < rows; ++row)
        {
            const int h = degree[row * block];
            // ここでは上下を合わせた総次数が同じ項をそろえて変換する。
            std::fill(left.begin(), left.end(), 0);
            std::fill(right.begin(), right.end(), 0);
            for (int i = 0; i < block; ++i)
            {
                const int last = i * width + h + degree[i];
                for (int j = 0; j <= h; ++j)
                {
                    left[last - j] = x[offset[row] + i + j * block];
                    right[last - j] = y[offset[row] + i + j * block];
                }
            }
            Pascal<false>(lower, width * block, width, [&](int i, int step)
            {
                Combine<false>(left.data() + i, left.data() + i - step, step);
                Combine<false>(right.data() + i, right.data() + i - step, step);
            });
            for (int i = 0; i < block; ++i)
            {
                MultiplyRanks(left.data() + i * width, right.data() + i * width, h + degree[i], total);
            }
            Pascal<true>(lower, width * block, width, [&](int i, int step)
            {
                Combine<true>(left.data() + i, left.data() + i - step, step);
            });
            // 逆変換で必要な上位次数は h 以上。各桁を反転した行の長さに一致する。
            for (int i = 0; i < block; ++i)
            {
                for (int j = 0; j <= total - low_degree - h; ++j)
                {
                    output[offset[rows - 1 - row] + i + j * block] = left[i * width + h + degree[i] + j];
                }
            }
        }
        Pascal<true>(upper, rows, 1, [&](int start, int step)
        {
            for (int i = start; i < start + step; ++i)
            {
                const int rev = rows - 1 - i;
                Combine<true>(output.data() + offset[rev], output.data() + offset[rev + step] + block,
                              offset[rev + 1] - offset[rev]);
            }
        });
        for (int i = 0; i < rows; ++i)
        {
            for (int j = 0; j < block; ++j)
            {
                const int t = i * block + j;
                scale[t] = Wide{output[offset[rows - 1 - i] + j]} * normalization[t] % kMod;
            }
        }
        return scale;
    }

    static constexpr int kChunk = 64;

    struct Plan
    {
        int mask = 0, length = 0, rows = 0;
        Wide cost = ~Wide{0};
    };

    // NTT を行う軸を高々3個選ぶ。幅が近くても変換長の切り上げにより
    // 費用が変わるため、幅の順に固定せず全候補を比較する。
    static Plan Choose(Shape dims)
    {
        const int axes = static_cast<int>(dims.size());
        Plan best;
        const auto consider = [&](int mask, int space)
        {
            const int length = std::bit_ceil(static_cast<unsigned>(space));
            if (length < kChunk)
            {
                return;
            }
            int rows = 1;
            Wide products = 1;
            for (int i = 0; i < axes; ++i)
            {
                if ((mask >> i & 1) == 0)
                {
                    const int d = dims[i];
                    rows *= d;
                    // 2つの次数の和が d 未満になる組数。
                    products *= static_cast<Wide>(d) * (d + 1) / 2;
                }
            }
            // 周波数ごとの積の個数に、行の変換と配置の負担を加えた目安。
            const int row_cost = 16 + 4 * std::bit_width(static_cast<unsigned>(length));
            const Wide cost = length * (products + row_cost * rows);
            if (cost < best.cost)
            {
                best = {mask, length, rows, cost};
            }
        };
        for (int i = 0; i < axes; ++i)
        {
            const int space = 2 * dims[i] - 1;
            consider(1 << i, space);
            for (int j = 0; j < i; ++j)
            {
                const int mask = (1 << i) | (1 << j);
                const int pair = space * (2 * dims[j] - 1);
                consider(mask, pair);
                for (int k = 0; k < j; ++k)
                {
                    consider(mask | (1 << k), pair * (2 * dims[k] - 1));
                }
            }
        }
        return best;
    }

    // i は外側の桁で指定する行番号。各桁で j <= i なら、もう一方の
    // 行番号は繰り下がりなしの i-j になる。行を降順に処理し、x に上書きする。
    static void MultiplyRows(Word *x, const Word *y, const std::vector<std::vector<int>> &pairs)
    {
        for (int i = static_cast<int>(pairs.size()) - 1; i >= 0; --i)
        {
            Wide sum[kChunk]{};
            int used = 0;
            for (const int j : pairs[i])
            {
                if (used == 17)
                {
                    // 上位32ビットだけ剰余に換算する。
                    // 2^32 mod p = 301989884 なので、さらに17積を足しても64ビットに収まる。
                    for (auto &v : sum)
                    {
                        v = (v >> 32) * ((Wide{1} << 32) % kMod) + static_cast<Word>(v);
                    }
                    used = 0;
                }
                const Word *left = x + j * kChunk;
                const Word *right = y + (i - j) * kChunk;
                for (int k = 0; k < kChunk; ++k)
                {
                    sum[k] += Wide{left[k]} * right[k];
                }
                ++used;
            }
            for (int k = 0; k < kChunk; ++k)
            {
                x[i * kChunk + k] = sum[k] % kMod;
            }
        }
    }

    static Buffer Split(Shape dims, Plan plan, Input a, Input b)
    {
        const int rows = plan.rows, length = plan.length;
        // 元配列での添字は index[行] + offset[列]。code は桁を広げた後の列番号。
        std::vector<int> index(rows), offset(a.size() / rows), code(offset.size());
        std::vector<std::vector<int>> pairs(rows);
        pairs[0] = {0};
        int stride = 1, columns = 1, space = 1, row_stride = 1;
        for (int i = 0; i < static_cast<int>(dims.size()); ++i)
        {
            const int d = dims[i];
            if (plan.mask >> i & 1)
            {
                for (int j = 1; j < d; ++j)
                {
                    for (int k = 0; k < columns; ++k)
                    {
                        offset[j * columns + k] = offset[k] + j * stride;
                        code[j * columns + k] = code[k] + j * space;
                    }
                }
                columns *= d;
                space *= 2 * d - 1;
            }
            else
            {
                for (int j = 1; j < d; ++j)
                {
                    for (int k = 0; k < row_stride; ++k)
                    {
                        const int row = j * row_stride + k;
                        index[row] = index[k] + j * stride;
                        auto &list = pairs[row];
                        list.reserve((j + 1) * pairs[k].size());
                        for (int t = 0; t <= j; ++t)
                        {
                            for (const int p : pairs[k])
                            {
                                list.push_back(t * row_stride + p);
                            }
                        }
                    }
                }
                row_stride *= d;
            }
            stride *= d;
        }

        // 64個の周波数をまとめ、対応する全行を連続した領域に置く。
        Buffer x(rows * length), y(x.size()), left(length), right(length);
        NTT<> ntt;
        for (int i = 0; i < rows; ++i)
        {
            std::fill(left.begin(), left.end(), 0);
            std::fill(right.begin(), right.end(), 0);
            for (int u = 0; u < columns; ++u)
            {
                const int pos = index[i] + offset[u];
                left[code[u]] = a[pos] % kMod;
                right[code[u]] = b[pos] % kMod;
            }
            ntt.transform(left);
            ntt.transform(right);
            for (int t = 0; t < length; t += kChunk)
            {
                std::copy_n(left.data() + t, kChunk, x.data() + rows * t + i * kChunk);
                std::copy_n(right.data() + t, kChunk, y.data() + rows * t + i * kChunk);
            }
        }
        for (int t = 0; t < length; t += kChunk)
        {
            MultiplyRows(x.data() + t * rows, y.data() + t * rows, pairs);
        }
        Buffer result(a.size());
        for (int i = 0; i < rows; ++i)
        {
            for (int t = 0; t < length; t += kChunk)
            {
                std::copy_n(x.data() + rows * t + i * kChunk, kChunk, left.data() + t);
            }
            ntt.transform(left, true);
            for (int u = 0; u < columns; ++u)
            {
                result[index[i] + offset[u]] = left[code[u]];
            }
        }
        return result;
    }

    static Buffer Colored(Shape dims, Input a, Input b)
    {
        const int groups = static_cast<int>(dims.size());
        const int n = static_cast<int>(a.size());
        const int length = std::bit_ceil(static_cast<unsigned>(2 * n - 1));
        std::vector<Buffer> x(groups, Buffer(length)), y = x;
        std::vector<int> color(n);
        // 各桁境界で floor(i/stride) を足したものが色。桁を一つ上げるときの
        // 増分は、直前までの色と一斉に繰り上がる境界の数から求める。
        int stride = 1;
        for (int j = 0; j < groups; ++j)
        {
            const int last = stride * dims[j];
            const int delta = (color[stride - 1] + j) % groups;
            for (int i = stride; i < last; ++i)
            {
                const int sum = color[i - stride] + delta;
                color[i] = sum >= groups ? sum - groups : sum;
            }
            stride = last;
        }
        for (int i = 0; i < n; ++i)
        {
            x[color[i]][i] = a[i] % kMod;
            y[color[i]][i] = b[i] % kMod;
        }
        NTT<> ntt;
        for (int c = 0; c < groups; ++c)
        {
            ntt.transform(x[c]);
            ntt.transform(y[c]);
        }
        // 4軸以上なので変換長は8の倍数。色の和をそのまま添字に使い、最後に折り返す。
        for (int i = 0; i < length; i += 8)
        {
            using Pack = std::array<Wide, 8>;
            std::array<Pack, 2 * kMaxAxes> product;
            std::fill_n(product.begin(), 2 * groups, Pack{});
            for (int c = 0; c < groups; ++c)
            {
                for (int d = 0; d < groups; ++d)
                {
                    for (int j = 0; j < 8; ++j)
                    {
                        product[c + d][j] += Wide{x[c][i + j]} * y[d][i + j];
                    }
                }
            }
            // 折り返した後も各色への寄与は18項以内。
            for (int c = 0; c < groups; ++c)
            {
                for (int j = 0; j < 8; ++j)
                {
                    x[c][i + j] = (product[c][j] + product[c + groups][j]) % kMod;
                }
            }
        }
        for (auto &row : x)
        {
            ntt.transform(row, true);
        }
        Buffer result(n);
        for (int i = 0; i < n; ++i)
        {
            result[i] = x[color[i]][i];
        }
        return result;
    }

public:
    static Buffer Compute(std::span<const std::size_t> dimensions, Input a, Input b)
    {
        constexpr std::size_t kMaxSize = std::size_t{1} << kMaxAxes;
        std::array<int, kMaxAxes> widths;
        std::size_t n = 1;
        int axes = 0, total = 0;
        for (const auto dimension : dimensions)
        {
            if (dimension == 0)
            {
                throw std::invalid_argument("multivariate_convolution: zero dimension");
            }
            if (dimension > kMaxSize / n)
            {
                throw std::length_error("multivariate_convolution: product exceeds 2^18");
            }
            if (dimension > 1)
            {
                widths[axes++] = static_cast<int>(dimension);
                total += static_cast<int>(dimension) - 1;
                n *= dimension;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (a.size() != n || b.size() != n)
        {
            throw std::invalid_argument("multivariate_convolution: sizes do not match dimensions");
        }
#endif
        const Shape dims(widths.data(), axes);
        if (axes <= 3)
        {
            return Packed(dims, a, b);
        }
        const Plan plan = Choose(dims);
        const bool rank = total <= 6 * axes && total * total <= 200 * axes;
        // 列挙する積の数を O(軸数 × 係数数) に制限する。二項変換が
        // 使えるときは、総次数の二乗に比例する計算量とも比較する。
        if (plan.cost <= 96 * std::bit_ceil(2 * n - 1) * axes && (!rank || 4 * plan.cost <= 5 * n * total * total))
        {
            return Split(dims, plan, a, b);
        }
        if (rank)
        {
            return Ranked(dims, a, b, total);
        }
        return Colored(dims, a, b);
    }
};
} // namespace detail

inline std::vector<std::uint32_t> multivariate_convolution(std::span<const std::size_t> dimensions,
                                                           std::span<const std::uint32_t> a,
                                                           std::span<const std::uint32_t> b)
{
    return detail::MultivariateProduct::Compute(dimensions, a, b);
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
