#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 3d98dbeb58a33bb74f4d8c0ab6e083fac93be561f0911da78cb737fb4285c9be
// Verify: https://atcoder.jp/contests/xmascon24/tasks/xmascon24_c
// Submission: https://atcoder.jp/contests/xmascon24/submissions/81647401

// Library: Math/Multivariate_FPS_Composition.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（変数ごとのTaylor展開）: https://www.cnblogs.com/zkyJuruo/p/18809573
// 参考（導関数を使う合成）: https://scrapbox.io/nachia-cp/%E5%A4%9A%E5%A4%89%E6%95%B0FPS_in_%E5%A4%9A%E9%A0%85%E5%BC%8F_O%28N%28log_N%29%5E2%29_%E6%99%82%E9%96%93%EF%BC%88zhoukangyang_%E3%81%AE%E3%83%96%E3%83%AD%E3%82%B0%E3%82%88%E3%82%8A%EF%BC%89
// 参考（Kinoshita–Liの合成）: https://arxiv.org/abs/2404.05177
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/multivariate_fps_composition.md
//
// API一覧
// multivariate_fps_compose(dimensions,outer,inner): 一変数多項式Fに多変数級数Gを代入し、各変数で打ち切る。
// dimensions[i] は変数iで残す次数の数。各幅は正、積Nは2^18以下。0変数ならN=1。
// outerはFの係数を定数項から並べた長さM≤2^18の列。空なら零。innerはGの係数N個。定数項は任意。
// Gと戻り値は第0変数の次数が最下位桁。入出力はuint32_tで、係数は998244353で割った余り。
// 変数の数をKとしてO(K+M log(M+1)+N log²(N+1))時間・O(M+N log(N+1))領域。
//
// [同梱の多変数畳み込み]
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
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#include <immintrin.h>
#endif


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

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
#ifndef SIRKIT_NTT_SIMD_DETAIL_DEFINED
#define SIRKIT_NTT_SIMD_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline bool ntt_avx2_available() noexcept {
    static const bool available=__builtin_cpu_supports("avx2");
    return available;
}
}
#endif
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

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
    static bool use_avx2(std::size_t n) noexcept {
        if constexpr(montgomery_)return n>=16 && /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ntt_avx2_available();
        else return false;
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline __m256i vector_reduce(__m256i value) noexcept {
        const auto mod=_mm256_set1_epi32(static_cast<int>(Mod));
        return _mm256_min_epu32(value,_mm256_sub_epi32(value,mod));
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline __m256i vector_add(__m256i a,__m256i b) noexcept {
        const auto sum=_mm256_add_epi32(a,b);return _mm256_min_epu32(sum,_mm256_sub_epi32(sum,_mm256_set1_epi32(static_cast<int>(2*Mod))));
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline __m256i vector_subtract(__m256i a,__m256i b) noexcept {
        const auto difference=_mm256_sub_epi32(a,b);return _mm256_min_epu32(difference,_mm256_add_epi32(difference,_mm256_set1_epi32(static_cast<int>(2*Mod))));
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline __m256i vector_multiply(__m256i a,__m256i b) noexcept {
        const auto mod=_mm256_set1_epi32(static_cast<int>(Mod));
        const auto inverse=_mm256_set1_epi32(static_cast<int>(negative_inverse_));
        const auto even=_mm256_mul_epu32(a,b);
        const auto odd=_mm256_mul_epu32(_mm256_srli_epi64(a,32),_mm256_srli_epi64(b,32));
        const auto q_even=_mm256_mul_epu32(even,inverse),q_odd=_mm256_mul_epu32(odd,inverse);
        const auto reduced_even=_mm256_srli_epi64(_mm256_add_epi64(even,_mm256_mul_epu32(q_even,mod)),32);
        const auto reduced_odd=_mm256_add_epi64(odd,_mm256_mul_epu32(q_odd,mod));
        return _mm256_blend_epi32(reduced_even,reduced_odd,0xaa);
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    // 4点段の偶数レーンの根は1。奇数レーンだけ虚数単位の根を掛ける。
    static inline __m256i vector_multiply_quarter_root(__m256i value, __m256i imaginary) noexcept {
        const auto odd = _mm256_mul_epu32(_mm256_srli_epi64(value, 32), imaginary);
        const auto q = _mm256_mul_epu32(odd, _mm256_set1_epi32(static_cast<int>(negative_inverse_)));
        const auto reduced = _mm256_add_epi64(odd, _mm256_mul_epu32(q, _mm256_set1_epi32(static_cast<int>(Mod))));
        return _mm256_blend_epi32(value, reduced, 0xaa);
    }
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline __m256i vector_multiply_prepared(__m256i a, __m256i b,
                                                  __m256i b_times_negative_inverse) noexcept {
        const auto mod = _mm256_set1_epi32(static_cast<int>(Mod));
        const auto even = _mm256_mul_epu32(a, b);
        const auto odd = _mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b, 32));
        const auto q_even = _mm256_mul_epu32(a, b_times_negative_inverse);
        const auto q_odd = _mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b_times_negative_inverse, 32));
        const auto reduced_even = _mm256_srli_epi64(_mm256_add_epi64(even, _mm256_mul_epu32(q_even, mod)), 32);
        const auto reduced_odd = _mm256_add_epi64(odd, _mm256_mul_epu32(q_odd, mod));
        return _mm256_blend_epi32(reduced_even, reduced_odd, 0xaa);
    }
#ifndef SKIP_RUNTIME_CHECKS
    [[gnu::always_inline,gnu::target("avx2")]]
    static inline void vector_check(__m256i value) {
        const auto maximum=_mm256_set1_epi32(static_cast<int>(Mod-1));
        if(_mm256_movemask_epi8(_mm256_cmpeq_epi32(value,_mm256_min_epu32(value,maximum)))!=-1)
            throw std::invalid_argument("NTT: coefficient not normalized");
    }
#endif
    [[gnu::target("avx2")]]
    static void pointwise_avx2(std::vector<std::uint32_t>& a,const std::vector<std::uint32_t>& b) noexcept {
        for(std::size_t i=0;i<a.size();i+=8) {
            const auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+i));
            const auto y=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b.data()+i));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+i),vector_multiply(x,y));
        }
    }

    [[gnu::target("avx2")]]
    void prepare_avx2(std::size_t previous, std::size_t length) {
        for (std::size_t half = previous; half < length; half <<= 1) {
            const auto step = stage_roots_[std::countr_zero(half) + 1];
            const auto scale = _mm256_set1_epi32(static_cast<int>(step));
            std::size_t j = 0;
            for (; j + 8 <= half / 2; j += 8) {
                const auto value = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data() + half / 2 + j));
                const auto product = vector_multiply(value, scale);
                // 偶数べきと奇数べきを交互に並べる。
                const auto low = _mm256_unpacklo_epi32(value, product);
                const auto high = _mm256_unpackhi_epi32(value, product);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(roots_.data() + half + 2 * j), _mm256_permute2x128_si256(low, high, 0x20));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(roots_.data() + half + 2 * j + 8), _mm256_permute2x128_si256(low, high, 0x31));
            }
            for (; j < half / 2; ++j) {
                const auto value = roots_[half / 2 + j];
                roots_[half + 2 * j] = value;
                roots_[half + 2 * j + 1] = working_multiply(value, step);
            }
        }
    }
    template<bool Check>
    [[gnu::target("avx2")]]
    static std::vector<std::uint32_t> naive_avx2(std::vector<std::uint32_t>& a,std::vector<std::uint32_t>& b,std::size_t output) {
        if(a.size()>b.size())a.swap(b);
        std::vector<std::uint32_t> result(output);
        for(std::size_t i=0;i<a.size();++i) {
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr(Check)if(a[i]>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
            const auto encoded_coefficient = encode(a[i]);
            const auto coefficient=_mm256_set1_epi32(static_cast<int>(encoded_coefficient));
            const auto coefficient_times_inverse = static_cast<std::uint32_t>(std::uint64_t{encoded_coefficient} * negative_inverse_);
            const auto qcoefficient = _mm256_set1_epi32(static_cast<int>(coefficient_times_inverse));
            std::size_t j=0;
            for(;j+8<=b.size();j+=8) {
                const auto input=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b.data()+j));
#ifndef SKIP_RUNTIME_CHECKS
                if constexpr(Check)if(i==0)vector_check(input);
#endif
                const auto old=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(result.data()+i+j));
                const auto product=vector_reduce(vector_multiply_prepared(input,coefficient,qcoefficient));
                const auto sum=vector_reduce(_mm256_add_epi32(old,product));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(result.data()+i+j),sum);
            }
            for(;j<b.size();++j) {
#ifndef SKIP_RUNTIME_CHECKS
                if constexpr(Check)if(i==0&&b[j]>=Mod)throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                result[i+j]=add(result[i+j],multiply(a[i],b[j]));
            }
        }
        return result;
    }
    template<bool Check, bool SkipFirst = false>
    [[gnu::target("avx2")]]
    void forward_avx2(std::vector<std::uint32_t>& a, [[maybe_unused]] std::size_t remaining_length=0) const {
        const auto n=a.size();

        std::size_t length=SkipFirst ? remaining_length : n;
        for(;length>=32;length>>=2) {
            const auto quarter=length/4;
            for(std::size_t block=0;block<n;block+=length)for(std::size_t j=0;j<quarter;j+=8) {
                auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
                auto x1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+quarter));
                auto x2=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+2*quarter));
                auto x3=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+3*quarter));
                if constexpr (!SkipFirst) if(length==n) {
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr(Check){vector_check(x0);vector_check(x1);vector_check(x2);vector_check(x3);}
#endif
                    const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
                    x0=vector_multiply(x0,r2);x1=vector_multiply(x1,r2);x2=vector_multiply(x2,r2);x3=vector_multiply(x3,r2);
                }
                const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
                const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
                const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
                const auto v0=vector_add(x0,x2),v1=vector_add(x1,x3);
                const auto v2=vector_multiply(vector_subtract(x0,x2),first),v3=vector_multiply(vector_subtract(x1,x3),second);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(v0,v1));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+quarter),vector_multiply(vector_subtract(v0,v1),third));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+2*quarter),vector_add(v2,v3));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+3*quarter),vector_multiply(vector_subtract(v2,v3),third));
            }
        }
        if(length==16) {
            const auto half=length>>1;
            for(std::size_t block=0;block<n;block+=length) {
                std::size_t j=0;
                for(;j+8<=half;j+=8) {
                    auto u=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
                    auto v=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+half));
                    if constexpr (!SkipFirst) if(length==n) {
#ifndef SKIP_RUNTIME_CHECKS
                        if constexpr(Check){vector_check(u);vector_check(v);}
#endif
                        const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
                        u=vector_multiply(u,r2);v=vector_multiply(v,r2);
                    }
                    const auto roots=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+half+j));
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(u,v));
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+half),vector_multiply(vector_subtract(u,v),roots));
                }
                for(;j<half;++j) {
                    auto u=a[block+j],v=a[block+j+half];
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr(Check)if(length==n&&(u>=Mod||v>=Mod))throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                    if constexpr (!SkipFirst) if(length==n){u=encode(u);v=encode(v);}
                    a[block+j]=working_add(u,v);a[block+j+half]=working_multiply(working_subtract(u,v),roots_[half+j]);
                }
            }
        }
        const auto u4=_mm256_setr_epi32(0,1,0,1,4,5,4,5),v4=_mm256_setr_epi32(2,3,2,3,6,7,6,7);
        const auto r4=_mm256_set1_epi32(static_cast<int>(roots_[3]));
        const auto r8=_mm256_setr_epi32(static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]),static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]));
        for(std::size_t block=0;block<n;block+=8) {
            auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block));
            auto u=_mm256_permute2x128_si256(x,x,0),v=_mm256_permute2x128_si256(x,x,0x11);
            x=_mm256_blend_epi32(vector_add(u,v),vector_multiply(vector_subtract(u,v),r8),0xf0);
            u=_mm256_permutevar8x32_epi32(x,u4);v=_mm256_permutevar8x32_epi32(x,v4);
            x=_mm256_blend_epi32(vector_add(u,v),vector_multiply_quarter_root(vector_subtract(u,v),r4),0xcc);
            u=_mm256_shuffle_epi32(x,_MM_SHUFFLE(2,2,0,0));v=_mm256_shuffle_epi32(x,_MM_SHUFFLE(3,3,1,1));
            x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xaa);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block),x);
        }
    }
    template<bool Check>
    [[gnu::target("avx2")]]
    void forward_zero_padded_avx2(std::vector<std::uint32_t>& a) const {
        const auto n=a.size(), quarter=n/4;
        const auto r2=_mm256_set1_epi32(static_cast<int>(r_squared_));
        // 後半はresizeが補ったゼロ。初段のゼロの符号化と積を省く。
        for(std::size_t j=0;j<quarter;j+=8) {
            auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+j));
            auto x1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+quarter+j));
#ifndef SKIP_RUNTIME_CHECKS
            if constexpr(Check){vector_check(x0);vector_check(x1);}
#endif
            x0=vector_multiply(x0,r2);x1=vector_multiply(x1,r2);
            const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
            const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
            const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
            const auto v2=vector_multiply(x0,first),v3=vector_multiply(x1,second);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+j),vector_add(x0,x1));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+quarter+j),vector_multiply(vector_subtract(x0,x1),third));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+2*quarter+j),vector_add(v2,v3));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+3*quarter+j),vector_multiply(vector_subtract(v2,v3),third));
        }
        forward_avx2<false,true>(a,n/4);
    }
    template<bool Check, bool Encode>
    [[gnu::target("avx2")]]
    void forward_zero_quarters_avx2(std::vector<std::uint32_t>& a,
                                    std::size_t length, std::size_t active) const {
        const auto quarter=length/4;
        // 各区間の先頭active要素以外は、以前の段でもゼロのまま。
        for(std::size_t block=0;block<a.size();block+=length)for(std::size_t j=0;j<active;j+=8) {
            auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
            if constexpr(Encode) {
#ifndef SKIP_RUNTIME_CHECKS
                if constexpr(Check)vector_check(x0);
#endif
                x0=vector_multiply(x0,_mm256_set1_epi32(static_cast<int>(r_squared_)));
            }
            const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
            const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
            const auto v2=vector_multiply(x0,first);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),x0);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+quarter+j),vector_multiply(x0,third));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+2*quarter+j),v2);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+3*quarter+j),vector_multiply(v2,third));
        }
    }
    template<bool Check>
    [[gnu::target("avx2")]]
    void backward_avx2(std::vector<std::uint32_t>& a) const {
        const auto n=a.size();

        const auto u4=_mm256_setr_epi32(0,1,0,1,4,5,4,5),v4=_mm256_setr_epi32(2,3,2,3,6,7,6,7);
        const auto r4=_mm256_set1_epi32(static_cast<int>(roots_[3]));
        const auto r8=_mm256_setr_epi32(static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]),static_cast<int>(roots_[4]),static_cast<int>(roots_[5]),static_cast<int>(roots_[6]),static_cast<int>(roots_[7]));
        for(std::size_t block=0;block<n;block+=8) {
            auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block));
            auto u=_mm256_shuffle_epi32(x,_MM_SHUFFLE(2,2,0,0)),v=_mm256_shuffle_epi32(x,_MM_SHUFFLE(3,3,1,1));
            x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xaa);
            u=_mm256_permutevar8x32_epi32(x,u4);v=vector_multiply_quarter_root(_mm256_permutevar8x32_epi32(x,v4),r4);
            x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xcc);
            u=_mm256_permute2x128_si256(x,x,0);v=vector_multiply(_mm256_permute2x128_si256(x,x,0x11),r8);
            x=_mm256_blend_epi32(vector_add(u,v),vector_subtract(u,v),0xf0);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block),x);
        }

        std::size_t completed=8;
        for(std::size_t length=32;length<=n;) {
            const auto quarter=length/4;
            for(std::size_t block=0;block<n;block+=length)for(std::size_t j=0;j<quarter;j+=8) {
                const auto x0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
                const auto raw1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+quarter));
                const auto x2=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+2*quarter));
                const auto raw3=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+3*quarter));
                const auto first=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+quarter+j));
                const auto second=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+2*quarter+j));
                const auto third=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+3*quarter+j));
                const auto x1=vector_multiply(raw1,first),x3=vector_multiply(raw3,first);
                const auto v0=vector_add(x0,x1),v1=vector_subtract(x0,x1);
                const auto v2=vector_multiply(vector_add(x2,x3),second),v3=vector_multiply(vector_subtract(x2,x3),third);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(v0,v2));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+quarter),vector_add(v1,v3));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+2*quarter),vector_subtract(v0,v2));
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+3*quarter),vector_subtract(v1,v3));
            }
            completed=length;
            if(length>n/4)break;
            length*=4;
        }
        if(completed<n) {
            const auto length=n;
            const auto half=length>>1;
            for(std::size_t block=0;block<n;block+=length) {
                std::size_t j=0;
                for(;j+8<=half;j+=8) {
                    const auto u=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j));
                    const auto raw=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+block+j+half));
                    const auto roots=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(roots_.data()+half+j));
                    const auto v=vector_multiply(raw,roots);
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j),vector_add(u,v));
                    _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+block+j+half),vector_subtract(u,v));
                }
                for(;j<half;++j) {
                    const auto u=a[block+j],raw=a[block+j+half];
#ifndef SKIP_RUNTIME_CHECKS
                    if constexpr(Check)if(length==2&&(u>=Mod||raw>=Mod))throw std::invalid_argument("NTT: coefficient not normalized");
#endif
                    const auto v=working_multiply(raw,roots_[half+j]);
                    a[block+j]=working_add(u,v);a[block+j+half]=working_subtract(u,v);
                }
            }
        }
        // nはMod-1の約数（変換長は対応する2冪）。
        // d=(Mod-1)/nなら、n*(Mod-d)=(n-1)*Mod+1。
        // よってMod-dがnの逆元になる。
        const auto inverse_n=static_cast<std::uint32_t>(Mod - (Mod - 1) / static_cast<std::uint32_t>(n));
        const auto scale=_mm256_set1_epi32(static_cast<int>(inverse_n));
        const auto reverse=_mm256_setr_epi32(7,6,5,4,3,2,1,0);
        a[0]=working_normalize(working_multiply(a[0],inverse_n));
        std::size_t i=1;
        for(;i+8<=n/2;i+=8) {
            const auto lo=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+i));
            const auto hi=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a.data()+n-i-7));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+i),_mm256_permutevar8x32_epi32(vector_reduce(vector_multiply(hi,scale)),reverse));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(a.data()+n-i-7),_mm256_permutevar8x32_epi32(vector_reduce(vector_multiply(lo,scale)),reverse));
        }
        for(;i<n-i;++i) {
            const auto lo=working_normalize(working_multiply(a[i],inverse_n)),hi=working_normalize(working_multiply(a[n-i],inverse_n));
            a[i]=hi;a[n-i]=lo;
        }
        a[n/2]=working_normalize(working_multiply(a[n/2],inverse_n));
    }
#endif

    template <bool Check>
    void forward(std::vector<std::uint32_t>& a) const {
        const std::size_t n = a.size();
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if constexpr(montgomery_)if(use_avx2(n)){forward_avx2<Check>(a);return;}
#endif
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
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if constexpr(montgomery_) if(a.size()>=32 && input_size<=a.size()/2 && use_avx2(a.size())) {
            if(input_size<=a.size()/4) {
                // 長さは上限検査済み。8要素へ丸めても各区間の1/4以内に収まる。
                const auto active=(input_size+7)&~std::size_t{7};
                auto length=a.size();
                forward_zero_quarters_avx2<Check,true>(a,length,active);
                length/=4;
                while(length>=32 && active<=length/4) {
                    forward_zero_quarters_avx2<false,false>(a,length,active);
                    length/=4;
                }
                forward_avx2<false,true>(a,length);return;
            }
            forward_zero_padded_avx2<Check>(a);return;
        }
#endif
        forward<Check>(a);
    }
    template <bool Check>
    void backward(std::vector<std::uint32_t>& a) const {
        const std::size_t n = a.size();
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if constexpr(montgomery_)if(use_avx2(n)){backward_avx2<Check>(a);return;}
#endif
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
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if (use_avx2(a.size())) {
            pointwise_avx2(a, b);
            return;
        }
#endif
        for (std::size_t i = 0; i < a.size(); ++i) a[i] = working_multiply(a[i], b[i]);
    }

    template <bool Check>
    std::vector<std::uint32_t> compute(std::vector<std::uint32_t> a, std::vector<std::uint32_t> b) {
        const std::size_t output = result_size(a.size(), b.size());
        if (output == 0) return {};
        if (std::min(a.size(), b.size()) <= 32) {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
            if(use_avx2(output))return naive_avx2<Check>(a,b,output);
#endif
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
        #if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        const auto input_a=a.size(), input_b=b.size();
#endif
        a.resize(length); b.resize(length);
        #if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        forward_padded<Check>(a,input_a); forward_padded<Check>(b,input_b);
#else
        forward<Check>(a); forward<Check>(b);
#endif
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
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        if constexpr (montgomery_) if (length >= 256 && use_avx2(length)) {
            prepare_avx2(previous, length);
            return;
        }
#endif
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
        #if !defined(SIRKIT_DISABLE_SIMD) && (defined(__GNUC__) || defined(__clang__)) && (defined(__x86_64__) || defined(__i386__))
        forward_padded<false>(x,a.size());
#else
        forward<false>(x);
#endif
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

// SPDX-License-Identifier: CC0-1.0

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
#include <memory>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <new>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#if defined(__linux__)

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <sys/mman.h>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#endif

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

#ifndef SIRKIT_FPS_COMPOSITION_GRID_DEFINED
#define SIRKIT_FPS_COMPOSITION_GRID_DEFINED
namespace detail
{
class CompositionGrid
{
    friend class MultivariateComposer;
    using Word = std::uint32_t;
    using Row = std::vector<Word>;
    using Buffer = std::span<Word>;
    using Coefs = std::span<const Word>;
    static constexpr Word p = 998244353;
    const std::size_t n;

    struct Twiddle
    {
        Word w, hi;
        Twiddle() = default;
        explicit Twiddle(Word x) : w(x), hi(static_cast<Word>((std::uint64_t{x} << 32) / p))
        {
        }
    };
    std::span<Twiddle> roots, inv;
    struct Layer
    {
        Word *values;
        std::size_t length;
        bool direct = false;
    };
    std::vector<Layer> saved;
    struct Free
    {
        std::align_val_t alignment{64};
        void operator()(Word *address) const noexcept
        {
            ::operator delete(address, alignment);
        }
    };
    std::unique_ptr<Word[], Free> storage{nullptr, Free{}};
    std::size_t used = 0, workspace = 0;
    void allocate(std::size_t columns, bool trim)
    {
        std::size_t count = 0, capacity = 0;
        for (std::size_t d = n; d >= 2; d /= 2)
        {
            const auto q = std::min(n / d, columns);
            const auto len = q * d * ((q < columns || trim) ? 2 : 1);
            if (d == 2 && columns == n)
            {
                count += n;
            }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            else if (d < n && direct_width(d, len))
            {
                count += len;
            }
#endif
            else
            {
                count += d == n ? 2 * n : d <= 8 ? len : 2 * len;
            }
            if (d >= 16)
            {
                capacity = std::max(capacity, count + ((d < n && q < columns && wide(d, q)) ? 4 * n : 2 * d));
            }
        }
        allocate_words(2 * n + std::max(count, capacity));
        used = 2 * n;
    }
    static std::unique_ptr<Word[], Free> make_storage(std::size_t count, [[maybe_unused]] bool round_tail)
    {
        auto bytes = count * sizeof(Word);
        auto align = std::align_val_t{64};
#if defined(__linux__) && defined(MADV_HUGEPAGE)
        constexpr auto kPage = std::size_t{1} << 21;
        if (bytes >= (round_tail ? kPage / 2 : kPage))
        {
            align = std::align_val_t{kPage};
            if (round_tail)
            {
                bytes = (bytes + kPage - 1) & ~(kPage - 1);
            }
        }
#endif
        auto ptr = static_cast<Word *>(::operator new(bytes, align));
#if defined(__linux__) && defined(MADV_HUGEPAGE)
        if (align == std::align_val_t{kPage})
        {
            static_cast<void>(::madvise(ptr, bytes, MADV_HUGEPAGE));
        }
#endif
        return std::unique_ptr<Word[], Free>(ptr, Free{align});
    }
    void allocate_words(std::size_t count = 0)
    {
        // 変換の作業領域と根表を連続で確保する。根表は最後の n 要素。
        const auto half = std::max(n / 2, std::size_t{1});
        static_assert(sizeof(Twiddle) == 2 * sizeof(Word) && alignof(Twiddle) == alignof(Word));
        storage = make_storage(count + 4 * half, true);
        workspace = count;
        used = 0;
        const std::span<Twiddle> twiddles{::new (storage.get() + count) Twiddle[2 * half], 2 * half};
        roots = twiddles.first(half);
        inv = twiddles.last(half);
        roots[0] = inv[0] = Twiddle(1);
        for (std::size_t i = 1; i < roots.size(); i *= 2)
        {
            const auto w = power(3, (p - 1) / (4 * i));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (i >= 8 && vectorized())
            {
                build_roots(i, w);
                continue;
            }
#endif
            for (std::size_t j = 0; j < i; j++)
            {
                roots[i + j] = Twiddle(mul(roots[j].w, w));
            }
            // 同じ段を逆順にたどるとビット反転後の指数が補数になる。
            // 逆根はその符号を変えたもの。w*2^32/p は整数でない。
            for (std::size_t j = 0; j < i; j++)
            {
                auto &t = inv[2 * i - 1 - j];
                t.w = p - roots[i + j].w;
                t.hi = ~roots[i + j].hi;
            }
        }
    }
    void save(std::size_t count)
    {
        saved.push_back({storage.get() + used, count});
        used += count;
    }
    static Word red(Word x)
    {
        return std::min(x, x - p * 2);
    }
    static Word add(Word a, Word b)
    {
        return red(a + b);
    }
    static Word sub(Word a, Word b)
    {
        return red(a + 2 * p - b);
    }
    static Word normalize(Word a)
    {
        return std::min(a, a - p);
    }
    static Word mul(Word a, Word b)
    {
        return static_cast<Word>(std::uint64_t{a} * b % p);
    }
    static Word power(Word a, Word b)
    {
        Word r = 1;
        for (; b; b >>= 1)
        {
            if (b & 1)
            {
                r = mul(a, r);
            }
            a = mul(a, a);
        }
        return r;
    }
    static Word times(Word a, Twiddle w)
    {
        return a * w.w - Word((std::uint64_t{a} * w.hi) >> 32) * p;
    }
    static Word invlength(std::size_t m)
    {
        return p - ((p - 1) >> std::countr_zero(m));
    }

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    static bool vectorized()
    {
        return ntt_avx2_available();
    }
    static bool direct_width(std::size_t d, std::size_t len)
    {
        return d >= 8 && d <= 64 && len >= 8 * d && vectorized();
    }
    using V = __m256i;
    struct Ratio
    {
        V w, hi;
    };
    [[gnu::target("avx2")]]
    static V load(const void *a)
    {
        return _mm256_loadu_si256(static_cast<const V *>(a));
    }
    [[gnu::target("avx2")]]
    static void put(void *a, V x)
    {
        _mm256_storeu_si256(static_cast<V *>(a), x);
    }
    [[gnu::target("avx2")]]
    static V fill(Word a)
    {
        return _mm256_set1_epi32(static_cast<int>(a));
    }
    [[gnu::target("avx2")]]
    static V plus(V x, V y)
    {
        return _mm256_add_epi32(x, y);
    }
    [[gnu::target("avx2")]]
    static V minus(V x, V y)
    {
        return _mm256_sub_epi32(x, y);
    }
    [[gnu::target("avx2")]]
    static V red(V x)
    {
        return _mm256_min_epu32(x, minus(x, fill(p * 2)));
    }
    [[gnu::target("avx2")]]
    static V add(V x, V y)
    {
        return red(plus(x, y));
    }
    [[gnu::target("avx2")]]
    static V sub(V x, V y)
    {
        const V r = minus(x, y);
        return _mm256_min_epu32(r, plus(r, fill(2 * p)));
    }
    [[gnu::target("avx2")]]
    static Ratio pack(Twiddle w)
    {
        return {fill(w.w), fill(w.hi)};
    }
    template <bool Replicate = true>
    [[gnu::target("avx2")]]
    static V times(V x, const Ratio &m)
    {
        const auto a0 = _mm256_mul_epu32(x, m.hi);
        const auto a1 =
            _mm256_mul_epu32(_mm256_srli_epi64(x, 32), Replicate ? m.hi : _mm256_srli_epi64(m.hi, 32));
        const V q = _mm256_blend_epi32(_mm256_srli_epi64(a0, 32), a1, 0xaa);
        return minus(_mm256_mullo_epi32(x, m.w), _mm256_mullo_epi32(q, fill(p)));
    }
    // x*2^32=p*hi+z なので hi は -z/p (mod 2^32) で求められる。
    // w と w*2^32 を交互に並べ、新しい根と z を一緒に計算する。
    [[gnu::target("avx2")]]
    void build_roots(std::size_t i, Word w)
    {
        const auto t = Twiddle(w), u = Twiddle(mul(w, kRadix));
        const Ratio v{_mm256_blend_epi32(fill(w), fill(u.w), 0xaa),
                      _mm256_blend_epi32(fill(t.hi), fill(u.hi), 0xaa)};
        const auto factor = _mm256_blend_epi32(fill(1), fill(0 - kInverse), 0xaa);
        const auto negative = _mm256_blend_epi32(fill(p), fill(~Word{0}), 0xaa);
        for (std::size_t j = 0; j < i; j += 4)
        {
            const auto a = times<false>(_mm256_shuffle_epi32(load(roots.data() + j), 0xa0), v);
            const auto r = _mm256_mullo_epi32(tighten(a), factor);
            put(roots.data() + i + j, r);
            put(inv.data() + 2 * i - j - 4, minus(negative, _mm256_permute4x64_epi64(r, 0x1b)));
        }
    }
    template <bool Inverse, bool Lazy = false, bool Replicate = true>
    [[gnu::target("avx2")]]
    static void butterfly(V &x, V &y, const Ratio &w)
    {
        if constexpr (Inverse)
        {
            const V t = add(x, y);
            y = times<Replicate>(plus(minus(x, y), fill(p * 2)), w);
            x = t;
        }
        else
        {
            const V b = times<Replicate>(y, w);
            x = red(x);
            if constexpr (Lazy)
            {
                y = plus(minus(x, b), fill(2 * p));
                x = plus(x, b);
            }
            else
            {
                y = sub(x, b);
                x = add(x, b);
            }
        }
    }
    template <int J>
    [[gnu::target("avx2")]]
    static V cross(V a, V b)
    {
        return _mm256_castps_si256(_mm256_shuffle_ps(_mm256_castsi256_ps(a), _mm256_castsi256_ps(b), J));
    }
    template <bool Inverse, int H>
    [[gnu::target("avx2")]]
    static void narrow(Word *a, std::size_t k, const Twiddle *tw)
    {
        for (std::size_t i = 0; i < k; i += 8 / H, a += 16)
        {
            const V v = load(a), z = load(a + 8);
            V x, y;
            Ratio w;
            if constexpr (H == 4)
            {
                x = _mm256_permute2x128_si256(v, z, 0x20);
                y = _mm256_permute2x128_si256(v, z, 0x31);
                const V t =
                    _mm256_broadcastsi128_si256(_mm_loadu_si128(reinterpret_cast<const __m128i *>(tw + i)));
                w = {_mm256_permutevar8x32_epi32(t, _mm256_setr_epi32(0, 0, 0, 0, 2, 2, 2, 2)),
                     _mm256_permutevar8x32_epi32(t, _mm256_setr_epi32(1, 1, 1, 1, 3, 3, 3, 3))};
            }
            if constexpr (H == 2)
            {
                x = _mm256_unpacklo_epi64(v, z);
                y = _mm256_unpackhi_epi64(v, z);
                V t = load(tw + i);
                w = {_mm256_permutevar8x32_epi32(t, _mm256_setr_epi32(0, 0, 4, 4, 2, 2, 6, 6)),
                     _mm256_permutevar8x32_epi32(t, _mm256_setr_epi32(1, 1, 5, 5, 3, 3, 7, 7))};
            }
            if constexpr (H == 1)
            {
                x = cross<0x88>(v, z);
                y = cross<0xdd>(v, z);
                V a1 = load(tw + i), b = load(tw + i + 4);
                w = {cross<0x88>(a1, b), cross<0xdd>(a1, b)};
            }
            butterfly<Inverse, false, (H != 1)>(x, y, w);
            if constexpr (H == 4)
            {
                put(a, _mm256_permute2x128_si256(x, y, 0x20));
                put(a + 8, _mm256_permute2x128_si256(x, y, 0x31));
            }
            if constexpr (H == 2)
            {
                put(a, _mm256_unpacklo_epi64(x, y));
                put(a + 8, _mm256_unpackhi_epi64(x, y));
            }
            if constexpr (H == 1)
            {
                put(a, _mm256_unpacklo_epi32(x, y));
                put(a + 8, _mm256_unpackhi_epi32(x, y));
            }
        }
    }
    template <bool Inverse, bool Lazy>
    [[gnu::target("avx2")]]
    static void full(Word *a, std::size_t k, std::size_t h, const Twiddle *tw)
    {
        if (tw->w == 1 && h >= 64)
        {
            for (std::size_t j = 0; j < h; j += 8)
            {
                V x = load(a + j), y = load(a + j + h);
                if constexpr (!Inverse)
                {
                    x = red(x);
                    y = red(y);
                }
                put(a + j, Lazy ? plus(x, y) : add(x, y));
                put(a + j + h, Lazy ? plus(minus(x, y), fill(2 * p)) : sub(x, y));
            }
            --k;
            a += 2 * h;
            ++tw;
        }
        for (std::size_t i = 0; i < k; ++i, a += 2 * h)
        {
            const Ratio w = pack(tw[i]);
            for (std::size_t j = 0; j < h; j += 8)
            {
                V x = load(a + j), y = load(a + h + j);
                butterfly<Inverse, Lazy>(x, y, w);
                put(a + j, x);
                put(a + h + j, y);
            }
        }
    }
#endif

    static void scale(Word *data, std::size_t len, Word by)
    {
        const Twiddle s(by);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (len >= 8 && vectorized())
        {
            return scale8(data, len, s);
        }
#endif
        for (std::size_t i = 0; i < len; ++i)
        {
            data[i] = times(data[i], s);
        }
    }
    template <bool Inverse>
    static void step(Word *values, std::size_t k, std::size_t h, const Twiddle *factors,
                     [[maybe_unused]] bool last = true)
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (k * h >= 8 && vectorized())
        {
            return step8<Inverse>(values, k, h, factors, last);
        }
#endif
        for (std::size_t i = 0; i < k; ++i)
        {
            auto a = values + 2 * i * h;
            const auto w = factors[i];
            for (std::size_t j = 0; j < h; ++j)
            {
                const Word x = a[j], y = a[h + j];
                if constexpr (Inverse)
                {
                    a[j] = add(x, y);
                    a[h + j] = times(x + 2 * p - y, w);
                }
                else
                {
                    const Word t = times(y, w);
                    a[j] = add(x, t);
                    a[h + j] = sub(x, t);
                }
            }
        }
    }
    void forward(Word *a, std::size_t m, std::size_t d, bool odd = false) const
    {
        for (std::size_t k = 1, h = m * d / 2; k < m; k *= 2, h /= 2)
        {
            step<false>(a, k, h, roots.data() + (odd ? k : 0), 2 * k == m);
        }
    }
    void backward(Word *a, std::size_t m, std::size_t d) const
    {
        for (std::size_t k = m / 2, h = d; k; k /= 2, h *= 2)
        {
            step<true>(a, k, h, inv.data());
        }
        scale(a, m * d, invlength(m));
    }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    [[gnu::target("avx2")]]
    static void shift8(Word *a, std::size_t h, Twiddle s, Twiddle t)
    {
        const Ratio r = pack(s), u = pack(t);
        for (std::size_t i = 0; i < h; i += 8)
        {
            const V x = load(a + i), y = load(a + h + i);
            const V p0 = times(plus(x, y), r), p1 = times(plus(minus(x, y), fill(2 * p)), u);
            put(a + i, add(p0, p1));
            put(a + h + i, sub(p0, p1));
        }
    }
#endif
    // 偶根から奇根 (または逆) への補間。往復の隣り合う最終段と初段を併合。
    // 2点の和に 1/q、差に ±sqrt(-1)/q を掛けてから和差を取る。
    void shift_axis(Word *a, std::size_t q, std::size_t d, bool backwards = false) const
    {
        if (q == 1)
        {
            return;
        }
        for (std::size_t k = q / 2, h = d; k > 1; k /= 2, h *= 2)
        {
            step<true>(a, k, h, inv.data() + (backwards ? k : 0));
        }
        const auto h = q * d / 2;
        const Twiddle s(invlength(q)), t(mul(s.w, backwards ? inv[1].w : roots[1].w));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (h >= 8 && vectorized())
        {
            shift8(a, h, s, t);
        }
        else
#endif
            for (std::size_t i = 0; i < h; ++i)
            {
                const Word x = a[i], y = a[h + i];
                const auto p0 = times(x + y, s), p1 = times(x + 2 * p - y, t);
                a[i] = add(p0, p1);
                a[h + i] = sub(p0, p1);
            }
        for (std::size_t k = 2, w = q * d / 4; k < q; k *= 2, w /= 2)
        {
            step<false>(a, k, w, roots.data() + (backwards ? 0 : k), 2 * k == q);
        }
    }
    void extend(Buffer a, std::size_t q, std::size_t d, bool monic)
    {
        const auto len = q * d;
        Word *t = a.data() + len;
        std::copy_n(a.data(), len, t);
        shift_axis(t, q, d);
        if (monic)
        {
            for (std::size_t i = 0; i < len; i += d)
            {
                t[i] = p - 1;
            }
        }
    }
    void upper(std::span<Word> c, std::size_t q, std::size_t d, bool monic)
    {
        const auto len = q * d;
        shift_axis(c.data() + len, q, d, true);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        // 最終段は n/2>=8。延長を止める前は len>=n、列の打ち切り時も
        // 射影は5項以上、合成は外側が長い場合だけなので列数は8以上。
        if (vectorized())
        {
            upper8(c.data(), len);
        }
        else
#endif
            for (std::size_t i = 0; i < len; ++i)
            {
                c[i] = mul(sub(c[i], c[len + i]), (p + 1) / 2);
            }
        if (monic)
        {
            for (std::size_t i = 0; i < len; i += d)
            {
                c[i] = 1;
            }
        }
    }
    void x_forward(const Word *src, Word *a, std::size_t d, std::size_t stride) const
    {
        const auto h = (d / 4) * stride;
        const Twiddle w = roots[1];
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (h >= 8 && vectorized())
        {
            forward_head8(src, a, h, w);
        }
        else
#endif
            for (std::size_t i = 0; i < h; ++i)
            {
                Word x = src[i], y = src[i + h], t = times(y, w);
                a[i] = add(x, y);
                a[i + h] = sub(x, y);
                a[i + h * 2] = add(x, t);
                a[i + h * 3] = sub(x, t);
            }
        for (std::size_t k = 4; k < d; k *= 2)
        {
            step<false>(a, k, h * 2 / k, roots.data(), 2 * k == d);
        }
    }
    void x_backward(Word *a, Word *dst, std::size_t d, std::size_t stride) const
    {
        const std::size_t h = d * stride;
        for (std::size_t k = d / 2; k > 1; k /= 2)
        {
            step<true>(a, k, h / (2 * k), inv.data());
        }
        Twiddle w(mul(kRadix, invlength(d)));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            return backward_tail8(a, dst, h, w);
        }
#endif
        for (std::size_t j = 0; j < h / 2; ++j)
        {
            dst[j] = times(a[j] + a[j + h / 2], w);
        }
    }
    static constexpr Word kRadix = (std::uint64_t{1} << 32) % p;
    static constexpr Word kInverse = 2 - p;
    static_assert(kInverse * p == 1);
    static Word product(Word a, Word b)
    {
        const auto t = std::uint64_t(a) * b;
        return Word((t >> 32) + p - ((std::uint64_t(Word(t) * kInverse) * p) >> 32));
    }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    [[gnu::target("avx2")]]
    static V product(V x, V y)
    {
        const auto x0 = _mm256_mul_epu32(x, y);
        const auto x1 = _mm256_mul_epu32(_mm256_srli_epi64(x, 32), _mm256_srli_epi64(y, 32));
        const auto q0 = _mm256_mul_epu32(x0, fill(kInverse));
        const auto q1 = _mm256_mul_epu32(x1, fill(kInverse));
        const auto a = minus(x0, _mm256_mul_epu32(q0, fill(p)));
        const auto b = minus(x1, _mm256_mul_epu32(q1, fill(p)));
        return plus(fill(p), _mm256_blend_epi32(_mm256_srli_epi64(a, 32), b, 0xaa));
    }
    [[gnu::target("avx2")]]
    static V reorder(V a)
    {
        return _mm256_permute4x64_epi64(a, 0xd8);
    }
    template <bool Project>
    [[gnu::target("avx2")]]
    void square8(Word *v, Word *w, const Word *t, std::size_t d) const
    {
        for (std::size_t j = 0; j < d; j += 8)
        {
            const auto a = load(t + 2 * j), b = load(t + 2 * j + 8);
            const auto x = cross<0x88>(a, b), y = cross<0xdd>(a, b);
            if constexpr (Project)
            {
                const V u = load(w + 2 * j), z = load(w + 2 * j + 8);
                put(w + j, reorder(sub(product(cross<0xdd>(u, z), x), product(cross<0x88>(u, z), y))));
            }
            const auto s = load(roots.data() + j / 2);
            const Ratio m = {_mm256_permutevar8x32_epi32(s, _mm256_setr_epi32(0, 0, 4, 4, 2, 2, 6, 6)),
                             _mm256_permutevar8x32_epi32(s, _mm256_setr_epi32(1, 1, 5, 5, 3, 3, 7, 7))};
            const auto e = product(x, x), o = times(product(y, y), m);
            const auto pos = _mm256_blend_epi32(minus(fill(2 * p), o), o, 0xaa);
            put(v + j, reorder(add(e, pos)));
        }
    }
    [[gnu::target("avx2")]]
    static void add_scaled(Word *dst, const Word *src, std::size_t count, Twiddle w)
    {
        const auto a = pack(w);
        std::size_t j = 0;
        for (; j + 8 <= count; j += 8)
        {
            put(dst + j, add(load(dst + j), times(load(src + j), a)));
        }
        for (; j < count; ++j)
        {
            dst[j] = add(dst[j], times(src[j], w));
        }
    }
    [[gnu::target("avx2")]]
    static void scale8(Word *data, std::size_t len, Twiddle s)
    {
        const Ratio v = pack(s);
        for (std::size_t i = 0; i < len; i += 8)
        {
            put(data + i, times(load(data + i), v));
        }
    }
    template <bool Inverse>
    [[gnu::target("avx2")]]
    static void step8(Word *values, std::size_t k, std::size_t h, const Twiddle *factors, bool last)
    {
        if (h >= 8)
        {
            if (!Inverse && !last)
            {
                return full<false, true>(values, k, h, factors);
            }
            return full<Inverse, false>(values, k, h, factors);
        }
        if (h == 4)
        {
            return narrow<Inverse, 4>(values, k, factors);
        }
        if (h == 2)
        {
            return narrow<Inverse, 2>(values, k, factors);
        }
        return narrow<Inverse, 1>(values, k, factors);
    }
    [[gnu::target("avx2")]]
    static void upper8(Word *c, std::size_t len)
    {
        for (std::size_t i = 0; i < len; i += 8)
        {
            auto a = sub(load(c + i), load(c + i + len));
            auto t = _mm256_srli_epi32(
                plus(a, _mm256_and_si256(_mm256_srai_epi32(_mm256_slli_epi32(a, 31), 31), fill(p))), 1);
            put(c + i, _mm256_min_epu32(t, minus(t, fill(p))));
        }
    }
    [[gnu::target("avx2")]]
    static void forward_head8(const Word *src, Word *a, std::size_t h, Twiddle w)
    {
        const auto tw = pack(w);
        for (std::size_t i = 0; i < h; i += 8)
        {
            V x = load(src + i), y = load(src + i + h), t = times(y, tw);
            put(a + i, plus(x, y));
            put(a + i + h, plus(minus(x, y), fill(2 * p)));
            put(a + i + h * 2, plus(x, t));
            put(a + i + h * 3, plus(minus(x, t), fill(2 * p)));
        }
    }
    [[gnu::target("avx2")]]
    static void backward_tail8(const Word *a, Word *dst, std::size_t h, Twiddle w)
    {
        auto s = pack(w);
        for (std::size_t j = 0; j < h / 2; j += 8)
        {
            put(dst + j, times(plus(load(a + j), load(a + j + h / 2)), s));
        }
    }
    [[gnu::target("avx2")]]
    static void multiply8(Word *a, const Word *b, const Word *c, std::size_t m)
    {
        for (std::size_t i = 0; i < m; i += 8)
        {
            put(a + i, product(load(b + i), load(c + i)));
        }
    }
    [[gnu::target("avx2")]]
    void restore8(Word *v, const Word *t, std::size_t d)
    {
        for (std::size_t j = d; j > 0;)
        {
            j -= 8;
            V y = reorder(load(v + j));
            const auto a = _mm256_unpacklo_epi32(y, y), b = _mm256_unpackhi_epi32(y, y);
            const auto u = product(a, load(t + 2 * j)), z = product(b, load(t + 2 * j + 8));
            put(v + 2 * j, _mm256_blend_epi32(u, minus(fill(2 * p), u), 0xaa));
            put(v + 2 * j + 8, _mm256_blend_epi32(z, minus(fill(2 * p), z), 0xaa));
        }
    }
#endif
    template <bool Project>
    void squares(Word *v, Word *w, const Word *t, std::size_t d)
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            return square8<Project>(v, w, t, d);
        }
#endif
        for (std::size_t j = 0; j < d; ++j)
        {
            const auto x = t[2 * j], y = t[2 * j + 1];
            if constexpr (Project)
            {
                w[j] = sub(product(w[2 * j + 1], x), product(w[2 * j], y));
            }
            v[j] = sub(product(x, x),
                       times(product(y, y), Twiddle((j & 1) ? p - roots[j / 2].w : roots[j / 2].w)));
        }
    }

    template <std::size_t D, bool Project>
    void bottom(Buffer a, Buffer numer, std::size_t len)
    {
        if constexpr (!Project)
        {
            save(len);
            std::copy_n(a.data(), len, saved.back().values);
        }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if constexpr (D == 4 || (Project && D == 2))
        {
            if (len >= 64 && vectorized())
            {
                return bottom8<D, Project>(a.data(), numer.data(), len);
            }
        }
#endif
        if constexpr (Project)
        {
            const Twiddle unit(kRadix);
            for (std::size_t i = 0; i < len; i += D)
            {
                Word row[D / 2];
                for (std::size_t k = 0; k < D / 2; ++k)
                {
                    const std::size_t m = 2 * k + 1;
                    Word v = 0;
                    for (std::size_t j = 0; j <= m; j += 2)
                    {
                        v = add(v, sub(product(numer[i + m - j], a[i + j]),
                                       product(numer[i + m - j - 1], a[i + j + 1])));
                    }
                    row[k] = times(v, unit);
                }
                std::copy_n(row, D / 2, numer.data() + i / 2);
            }
        }
        if constexpr (D > 2)
        {
            const Twiddle unit(kRadix);
            for (std::size_t i = 0; i < len; i += D)
            {
                Word row[D / 2];

                for (std::size_t k = 1; k < D / 2; ++k)
                {
                    Word t = 0;
                    for (std::size_t j = 0; j < k; ++j)
                    {
                        Word q = product(a[i + j], a[i + 2 * k - j]);
                        t = (j & 1) ? sub(t, q) : add(t, q);
                    }
                    Word q = product(a[i + k], a[i + k]);
                    row[k] = times((k & 1) ? sub(add(t, t), q) : add(add(t, t), q), unit);
                }
                row[0] = 1;
                std::copy_n(row, D / 2, a.data() + i / 2);
            }
        }
    }

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    template <int D, int Segment>
    [[gnu::target("avx2")]]
    static V bottom_block(const Word *a, V inputs)
    {
        V s = fill(0);
#pragma GCC unroll 4
        for (int j = 0; j < D / 2; ++j)
        {
            auto lane = [=](int i)
            {
                return Segment * 4 + (i / D) * (D / 2) + j;
            };
            V k = _mm256_setr_epi32(lane(0), lane(1), lane(2), lane(3), lane(4), lane(5), lane(6), lane(7));
            V q = load(a);
            const auto pick = [=](int i)
            {
                return i % D >= 2 * j ? i - 2 * j : -1;
            };
            if (j)
            {
                const V index =
                    _mm256_setr_epi32(pick(0), pick(1), pick(2), pick(3), pick(4), pick(5), pick(6), pick(7));
                q = _mm256_andnot_si256(_mm256_srai_epi32(index, 31), _mm256_permutevar8x32_epi32(q, index));
            }
            V p0 = product(_mm256_permutevar8x32_epi32(inputs, k), q);
            s = j ? add(s, p0) : p0;
        }
        return _mm256_blend_epi32(s, sub(fill(0), s), 0xaa);
    }
    template <int D>
    [[gnu::target("avx2")]]
    static void bottom_up(Word *a, Word *c, std::size_t len)
    {
        const auto by = pack(Twiddle(kRadix));
        for (std::size_t i = len; i > 0;)
        {
            i -= 16;
            const auto z = times(load(c + i / 2), by);
            put(c + i, bottom_block<D, 0>(a + i, z));
            put(c + i + 8, bottom_block<D, 1>(a + i + 8, z));
        }
    }
#endif
    template <std::size_t D>
    void bottom_reverse(Buffer c) const
    {
        const auto &a = saved.back().values;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (saved.back().length >= 16 && vectorized())
        {
            return bottom_up<D>(a, c.data(), saved.back().length);
        }
#endif
        const Twiddle unit(kRadix);
        for (std::size_t i = saved.back().length; i > 0;)
        {
            i -= D;
            for (std::size_t k = D; k > 0;)
            {
                --k;
                Word x = 0;
                for (std::size_t j = 0; j <= k / 2; ++j)
                {
                    x = add(x, product(a[i + k - j * 2], c[i / 2 + j]));
                }
                c[i + k] = times((k & 1) ? sub(0, x) : x, unit);
            }
        }
    }

    void restore(Word *v, const Word *t, std::size_t d)
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            return restore8(v, t, d);
        }
#endif
        for (std::size_t j = d; j > 0;)
        {
            --j;
            const auto x = v[j];
            v[2 * j] = product(x, t[2 * j]);
            v[2 * j + 1] = sub(0, product(x, t[2 * j + 1]));
        }
    }
    template <bool Project>
    void first_level(Buffer a, Buffer numer, Coefs g, Buffer v, Buffer w)
    {
        // q=1: Q(1)=1-G と Q(-1)=-1-G の差は定数。
        // 二乗側の差は 4*G_even、分子側の差は -2*P_odd。
        if constexpr (!Project)
        {
            save(2 * n);
        }
        auto t = Project ? v.data() : saved.back().values;
        x_forward(a.data(), t, n, 2);
        if constexpr (Project)
        {
            x_forward(numer.data(), w.data(), n, 2);
        }
        squares<Project>(a.data(), w.data(), t, n);
        x_backward(a.data(), a.data(), n, 1);
        a[n / 2] = a[0];
        for (std::size_t j = 1; j < n / 2; ++j)
        {
            Word x = 2 * j < g.size() ? g[j * 2] : 0;
            x = add(x, x);
            a[n / 2 + j] = add(a[j], add(x, x));
        }
        if constexpr (Project)
        {
            x_backward(w.data(), w.data(), n, 1);
            for (std::size_t j = 0; j < n / 2; ++j)
            {
                numer[j] = numer[2 * j + 1];
            }
            for (std::size_t j = 0; j < n / 2; ++j)
            {
                numer[n / 2 + j] = sub(w[j], add(numer[j], numer[j]));
                numer[j] = w[j];
            }
        }
    }

    void final_level(Buffer c, Word *v)
    {
        // y^1 の係数は H(-1) + (H(1)-H(-1))*Q(1,-x)/2。
        const auto t = saved.back().values;
        upper(c, 1, n / 2, false);
        x_forward(c.data(), v, n, 1);
        restore(v, t, n);
        x_backward(v, v, n, 2);
        for (std::size_t i = 0; i < n / 2; ++i)
        {
            c[i * 2] = normalize(add(v[i * 2], c[n / 2 + i]));
            c[i * 2 + 1] = normalize(v[i * 2 + 1]);
        }
    }

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    // 8×8 を転置する。終端で行幅が半分になったときは 4×8 を 8×4 に戻す。
    template <std::size_t rows = 8>
    [[gnu::target("avx2")]]
    static void tile(const Word *a, std::size_t h, Word *b, std::size_t w)
    {
        static_assert(rows == 4 || rows == 8);
        V z[rows], y[rows];
        for (std::size_t i = 0; i < rows; i += 2)
        {
            auto x = load(a + i * h), t = load(a + (i + 1) * h);
            y[i] = _mm256_unpacklo_epi32(x, t);
            y[i + 1] = _mm256_unpackhi_epi32(x, t);
        }
        for (std::size_t i = 0; i < rows; i += 4)
        {
            z[i] = _mm256_unpacklo_epi64(y[i], y[i + 2]);
            z[i + 1] = _mm256_unpackhi_epi64(y[i], y[i + 2]);
            z[i + 2] = _mm256_unpacklo_epi64(y[i + 1], y[i + 3]);
            z[i + 3] = _mm256_unpackhi_epi64(y[i + 1], y[i + 3]);
        }
        if constexpr (rows == 4)
        {
            for (std::size_t i = 0; i < 4; i += 2)
            {
                put(b + w * i, _mm256_permute2x128_si256(z[i], z[i + 1], 0x20));
                put(b + w * (i + 4), _mm256_permute2x128_si256(z[i], z[i + 1], 0x31));
            }
        }
        else
        {
            for (std::size_t i = 0; i < 4; ++i)
            {
                put(b + w * i, _mm256_permute2x128_si256(z[i], z[i + 4], 0x20));
                put(b + w * (i + 4), _mm256_permute2x128_si256(z[i], z[i + 4], 0x31));
            }
        }
    }
    // D=2,4。幅8以上の長い列は direct_tile が扱う。
    template <std::size_t D, bool Project>
    [[gnu::target("avx2")]]
    static void bottom8(Word *a, Word *b, std::size_t len)
    {
        const auto unit = pack(Twiddle(kRadix));
        for (std::size_t i = 0; i < len; i += 64)
        {
            alignas(64) Word x[64], y[64], q[32], r[32];
            tile(a + i, 8, x, 8);
            if constexpr (Project)
            {
                tile(b + i, 8, y, 8);
            }
            for (std::size_t h = 0; h < 8; h += D)
            {
                const auto *u = x + 8 * h, *v = y + 8 * h;
                for (std::size_t k = 0; k < D / 2; ++k)
                {
                    V t = fill(0);
                    if constexpr (Project)
                    {
                        for (std::size_t j = 0; j <= 2 * k; j += 2)
                        {
                            t = add(t, sub(product(load(v + 8 * (2 * k + 1 - j)), load(u + 8 * j)),
                                           product(load(v + 8 * (2 * k - j)), load(u + 8 * (j + 1)))));
                        }
                        put(r + 4 * h + 8 * k, times(t, unit));
                    }
                }
                if constexpr (D == 4)
                {
                    const auto a1 = load(u + 8);
                    const auto t = product(load(u), load(u + 16));
                    put(q + 4 * h, fill(1));
                    put(q + 4 * h + 8, times(sub(add(t, t), product(a1, a1)), unit));
                }
            }
            if constexpr (Project)
            {
                tile<4>(r, 8, b + i / 2, 4);
            }
            if constexpr (D == 4)
            {
                tile<4>(q, 8, a + i / 2, 4);
            }
        }
    }
    static constexpr std::size_t kTileD = 512;
    [[gnu::target("avx2")]]
    static V tighten(V x)
    {
        return _mm256_min_epu32(x, minus(x, fill(p)));
    }
    [[gnu::target("avx2")]]
    static V center(V x)
    {
        return minus(tighten(plus(x, fill(p / 2))), fill(p / 2));
    }
    // 0 に最も近い代表元を取り |x|,|y| <= p/2 とする。32(p/2)^2 < 2^63。
    // 上位 32 ビットも符号付きで絶対値は 2p 未満。2p だけずらしてから引く。
    [[gnu::target("avx2")]]
    static V finish_dot(V even, V odd)
    {
        const V q0 = _mm256_mul_epu32(even, fill(kInverse)), q1 = _mm256_mul_epu32(odd, fill(kInverse));
        const V q = _mm256_blend_epi32(_mm256_srli_epi64(_mm256_mul_epu32(q0, fill(p)), 32),
                                       _mm256_mul_epu32(q1, fill(p)), 0xaa);
        const V top = _mm256_blend_epi32(_mm256_srli_epi64(even, 32), odd, 0xaa);
        return sub(red(plus(top, fill(2 * p))), q);
    }
    [[gnu::target("avx2")]]
    static void from_four(const Word *a, Word *b)
    {
        const auto s = load(a), t = load(a + 8), u = load(a + 16), v = load(a + 24);
        const auto x = _mm256_permute2x128_si256(s, u, 0x20), y = _mm256_permute2x128_si256(s, u, 0x31);
        const auto p1 = _mm256_permute2x128_si256(t, v, 0x20), q = _mm256_permute2x128_si256(t, v, 0x31);
        const auto lo = _mm256_unpacklo_epi32(x, y), hi = _mm256_unpackhi_epi32(x, y);
        const auto low = _mm256_unpacklo_epi32(p1, q), high = _mm256_unpackhi_epi32(p1, q);
        put(b, _mm256_unpacklo_epi64(lo, low));
        put(b + 8, _mm256_unpackhi_epi64(lo, low));
        put(b + 16, _mm256_unpacklo_epi64(hi, high));
        put(b + 24, _mm256_unpackhi_epi64(hi, high));
    }
    // Q(-X) の各係数に 2^32 を掛けて保存。積和ごとに finish_dot の補正を一度だけ行う。
    // 縮約では [X^(2k)] Q(X)Q(-X) の対称な項を合わせ、復元では C(X^2)Q(-X) を求める。
    // 逆合成では T(X)T(-X) の偶数次に ±2 [X^(2k+1)] T(X) を足す。
    template <std::size_t D, bool Up, bool Diagonal = false>
    [[gnu::target("avx2")]]
    static void direct_tile(Word *a, std::size_t len, Word *t)
    {
        static_assert(D == 8 || D == 16 || D == 32 || D == 64);
        alignas(64) Word x[8 * D], r[8 * D];
        const auto by = pack(Twiddle(kRadix));
        for (std::size_t it = 0; it < len; it += 8 * D)
        {
            const auto i = Up ? len - 8 * D - it : it;
            // 復元では読み出す幅が半分、縮約では書き込む幅が半分。
            constexpr auto stride = D >> static_cast<unsigned>(Up);
            auto s = Diagonal ? r + 4 * D : t + i;
            if constexpr (stride == 4)
            {
                from_four(a + i / 2, x);
            }
            else
            {
                for (std::size_t j = 0; j < stride; j += 8)
                {
                    tile(a + (Up ? i / 2 : i) + j, stride, x + 8 * j, 8);
                }
            }
            for (std::size_t j = 0; j < stride; ++j)
            {
                const auto u = tighten(load(x + 8 * j));
                if constexpr (Up)
                {
                    put(x + 8 * j, center(u));
                }
                else
                {
                    if (!Diagonal || j < D / 2)
                    {
                        auto z = center(tighten(times(u, by)));
                        put(s + 8 * j, (j & 1) ? minus(fill(0), z) : z);
                    }
                    put(x + 8 * j, center(tighten(plus(u, u))));
                    if (j < D / 2)
                    {
                        put(r + 8 * j, center(u));
                    }
                }
            }
            std::size_t start = 0;
            if constexpr (!Up && !Diagonal)
            {
                put(r, fill(1));
                start = 1;
            }
            for (std::size_t k = start; k < (Up ? D : D / 2); ++k)
            {
                const auto stop = Up ? k / 2 : k;
                const auto a0 = Up ? load(x + 8 * stop) : load(r + 8 * k);
                const auto a1 = load(s + 8 * (Up ? k % 2 : k));
                V even = _mm256_mul_epi32(a0, a1),
                  odd = _mm256_mul_epi32(_mm256_srli_epi64(a0, 32), _mm256_srli_epi64(a1, 32));
                for (std::size_t j = 0; j < stop; ++j)
                {
                    const auto u = load(x + 8 * (Up ? j : 2 * k - j));
                    const auto v = load(s + 8 * (Up ? k - 2 * j : j));
                    even = _mm256_add_epi64(even, _mm256_mul_epi32(u, v));
                    odd = _mm256_add_epi64(
                        odd, _mm256_mul_epi32(_mm256_srli_epi64(u, 32), _mm256_srli_epi64(v, 32)));
                }
                auto value = finish_dot(even, odd);
                if constexpr (Diagonal)
                {
                    const auto y = red(plus(load(x + 8 * (2 * k + 1)), fill(2 * p)));
                    value = i < len / 2 ? add(value, y) : sub(value, y);
                }
                put(r + 8 * k, value);
            }
            constexpr auto dst = D >> static_cast<unsigned>(!Up);
            if constexpr (dst == 4)
            {
                tile<4>(r, 8, a + i / 2, 4);
            }
            else
            {
                for (std::size_t j = 0; j < dst; j += 8)
                {
                    tile(r + j * 8, 8, a + (Up ? i : i / 2) + j, dst);
                }
            }
        }
    }
    // 分子には [X^(2k+1)] P(X)Q(-X) が必要。分母の縮約で準備した Q(-X) を使う。
    template <std::size_t D>
    [[gnu::target("avx2")]]
    static void direct_project(Word *a, Word *numer, std::size_t len, Word *t)
    {
        direct_tile<D, false>(a, len, t);
        alignas(64) Word x[D * 8], r[D * 4];
        for (std::size_t i = 0; i < len; i += 8 * D)
        {
            for (std::size_t j = 0; j < D; j += 8)
            {
                tile(numer + i + j, D, x + 8 * j, 8);
            }
            for (std::size_t j = 0; j < D; ++j)
            {
                put(x + 8 * j, center(tighten(load(x + 8 * j))));
            }
            for (std::size_t k = 0; k < D / 2; ++k)
            {
                V sum = fill(0);
                for (std::size_t b = 0; b <= 2 * k + 1; b += 32)
                {
                    V even = fill(0), odd = fill(0);
                    for (std::size_t j = b; j < std::min<std::size_t>(b + 32, 2 * k + 2); ++j)
                    {
                        const auto u = load(x + 8 * (2 * k + 1 - j));
                        const auto v = load(t + i + 8 * j);
                        even = _mm256_add_epi64(even, _mm256_mul_epi32(u, v));
                        odd = _mm256_add_epi64(
                            odd, _mm256_mul_epi32(_mm256_srli_epi64(u, 32), _mm256_srli_epi64(v, 32)));
                    }
                    sum = add(sum, finish_dot(even, odd));
                }
                put(r + 8 * k, sum);
            }
            if constexpr (D == 8)
            {
                tile<4>(r, 8, numer + i / 2, 4);
            }
            else
            {
                for (std::size_t j = 0; j < D / 2; j += 8)
                {
                    tile(r + 8 * j, 8, numer + i / 2 + j, D / 2);
                }
            }
        }
    }
    template <bool Up, bool Diagonal = false>
    void direct_layer(std::size_t d, Word *a)
    {
        auto *t = Diagonal ? nullptr : saved.back().values;
        const auto len = Diagonal ? 2 * n : saved.back().length;
        if (d == 8)
        {
            return direct_tile<8, Up, Diagonal>(a, len, t);
        }
        if (d == 16)
        {
            return direct_tile<16, Up, Diagonal>(a, len, t);
        }
        if (d == 32)
        {
            return direct_tile<32, Up, Diagonal>(a, len, t);
        }
        direct_tile<64, Up, Diagonal>(a, len, t);
    }
    // 0 <= x,y,u,v < 2p の 2 項を加える。8p^2 < 2^63、補正後は 3p 未満。
    [[gnu::target("avx2")]]
    static V product_sum(V x, V y, V u, V v)
    {
        const auto x0 = _mm256_add_epi64(_mm256_mul_epu32(x, y), _mm256_mul_epu32(u, v));
        const auto x1 =
            _mm256_add_epi64(_mm256_mul_epu32(_mm256_srli_epi64(x, 32), _mm256_srli_epi64(y, 32)),
                             _mm256_mul_epu32(_mm256_srli_epi64(u, 32), _mm256_srli_epi64(v, 32)));
        const auto q0 = _mm256_mul_epu32(x0, fill(kInverse));
        const auto q1 = _mm256_mul_epu32(x1, fill(kInverse));
        const auto a = minus(x0, _mm256_mul_epu32(q0, fill(p)));
        const auto b = minus(x1, _mm256_mul_epu32(q1, fill(p)));
        return red(plus(fill(p), _mm256_blend_epi32(_mm256_srli_epi64(a, 32), b, 0xaa)));
    }
    // 8 本ずつ前後半をまとめて処理。A の逆変換の上半分に B の下半分を足す。
    [[gnu::target("avx2")]]
    void tile_merge(Word *a, std::size_t m, Word *dst) const
    {
        for (std::size_t k = m / 2, h = 16; k > 1; k /= 2, h *= 2)
        {
            full<true, false>(a, k, h, inv.data());
        }
        const auto scale = pack(Twiddle(mul(kRadix, invlength(m))));
        for (std::size_t j = 0; j < 4 * m; j += 8)
        {
            const auto x = load(a + 2 * j), y = load(a + 2 * j + 8 * m),
                       z = add(load(a + 2 * j + 8), load(a + 2 * j + 8 * m + 8));
            put(dst + j, times(add(x, y), scale));
            put(dst + j + 4 * m, times(add(sub(x, y), z), scale));
        }
    }
    // d>=64。X の前後半を隣り合うベクトルにして一緒に変換する。
    template <bool Up>
    [[gnu::target("avx2")]]
    void pair_tile(Word *a, std::size_t d)
    {
        alignas(64) Word work[8 * kTileD]{}, temp[16 * kTileD];
        const auto src = Up ? d / 2 : d, dst = Up ? d : d / 2, len = saved.back().length / 2;
        for (std::size_t it = 0; it < len; it += 8 * d)
        {
            const auto i = Up ? len - 8 * d - it : it;
            auto t = saved.back().values + 2 * i;
            const auto v = a + (Up ? i / 2 : i);
            for (std::size_t j = 0; j < src / 2; j += 8)
            {
                tile(v + j, src, work + j * 16, 16);
                tile(v + src / 2 + j, src, work + j * 16 + 8, 16);
            }
            x_forward(work, Up ? temp : t, src, 16);
            if constexpr (!Up)
            {
                for (std::size_t j = 0; j < 8 * d; j += 16)
                {
                    const auto x = load(t + 2 * j), y = load(t + 2 * j + 16);
                    const auto u = load(t + 2 * j + 8), v1 = load(t + 2 * j + 24);
                    put(temp + j, product(x, y));
                    put(temp + j + 8, product_sum(x, v1, y, u));
                }
            }
            else
            {
                for (std::size_t j = 8 * d; j > 0;)
                {
                    j -= 16;
                    const auto x = load(temp + j), y = load(temp + j + 8);
                    for (std::size_t r = 0; r < 32; r += 16)
                    {
                        const auto h = 2 * j + r;
                        const auto u = load(t + (h ^ 16)), v1 = load(t + (h ^ 16) + 8);
                        put(temp + h, product(x, u));
                        put(temp + h + 8, product_sum(x, v1, y, u));
                    }
                }
            }
            tile_merge(temp, dst, work);
            for (std::size_t j = 0; j < dst; j += 8)
            {
                tile(work + j * 8, 8, a + (Up ? i : i / 2) + j, dst);
            }
        }
    }
    [[gnu::target("avx2")]]
    void tile_project(Word *a, std::size_t len, std::size_t d, Word *aux)
    {
        alignas(64) Word work[8 * kTileD]{}, temp[16 * kTileD], z[8 * kTileD], u[16 * kTileD];
        for (std::size_t i = 0; i < len; i += 8 * d)
        {
            for (std::size_t j = 0; j < d; j += 8)
            {
                tile(a + i + j, d, work + j * 8, 8);
            }
            Word *t = temp;
            x_forward(work, t, d, 16);
            for (std::size_t j = 0; j < d; j += 8)
            {
                tile(aux + i + j, d, work + j * 8, 8);
            }
            x_forward(work, u, d, 16);
            for (std::size_t j = 0; j < d; j += 2)
            {
                const auto m = pack(roots[j / 2]);
                const auto x = load(t + 16 * j), y = load(t + 16 * j + 8);
                const auto r = load(t + 16 * j + 16), s = load(t + 16 * j + 24);
                put(z + 8 * j, sub(product(x, x), times(product(y, y), m)));
                put(z + 8 * j + 8, add(product(r, r), times(product(s, s), m)));
                put(u + 8 * j, sub(product(load(u + 16 * j + 8), x), product(load(u + 16 * j), y)));
                put(u + 8 * j + 8, sub(product(load(u + 16 * j + 24), r), product(load(u + 16 * j + 16), s)));
            }
            x_backward(z, z, d, 8);
            for (std::size_t j = 0; j < d / 2; j += 8)
            {
                tile(z + j * 8, 8, a + i / 2 + j, d / 2);
            }
            x_backward(u, u, d, 8);
            for (std::size_t j = 0; j < d / 2; j += 8)
            {
                tile(u + j * 8, 8, aux + i / 2 + j, d / 2);
            }
        }
    }
#endif

    // X 方向が長いときは先に変換してから Y 方向に補間する。

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    [[gnu::target("avx2")]]
    static void half_restore8(Word *a, const Word *t, std::size_t d)
    {
        for (std::size_t j = d / 2; j;)
        {
            j -= 8;
            const auto x = reorder(load(a + j)), y = reorder(load(a + d + j));
            for (std::size_t k = 0; k < 2; ++k)
            {
                const auto h = 2 * j + k * 8;
                const auto f = k ? _mm256_unpackhi_epi32(x, x) : _mm256_unpacklo_epi32(x, x);
                const auto g = k ? _mm256_unpackhi_epi32(y, y) : _mm256_unpacklo_epi32(y, y);
                const auto u = _mm256_shuffle_epi32(load(t + h), 0xb1);
                const auto v = _mm256_shuffle_epi32(load(t + d + h), 0xb1);
                put(a + h, product(f, u));
                put(a + d + h, add(product(f, v), product(g, u)));
            }
        }
    }
#endif
    void half_restore(Word *a, const Word *src, const Word *t, std::size_t d) const
    {
        x_forward(src, a, d / 2, 1);
        x_forward(src + d / 4, a + d, d / 2, 1);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            return half_restore8(a, t, d);
        }
#endif
        for (std::size_t j = d / 2; j;)
        {
            --j;
            auto x = a[j], y = a[d + j];
            for (std::size_t k = 0; k < 2; ++k)
            {
                const auto h = 2 * j + k, r = h ^ std::size_t(1);
                a[h] = product(x, t[r]);
                a[d + h] = add(product(x, t[d + r]), product(y, t[r]));
            }
        }
    }
    void split_forward(const Word *src, Word *t, std::size_t d) const
    {
        x_forward(src, t, d, 1);
        x_forward(src + d / 2, t + d, d, 1);
    }
    // Y^q=1 側の x 変換を再利用し、Y^q=-1 側は Y 方向だけを変換する。
    void wide_forward(const Word *a, Word *v, Word *odd, std::size_t d, std::size_t q) const
    {
        for (std::size_t i = 0; i < n; i += d)
        {
            split_forward(a + i, v + 2 * i, d);
        }
        std::copy_n(v, 2 * n, odd);
        shift_axis(odd, q, 2 * d);
    }
    template <bool Project>
    void wide_layer(Buffer &a, Buffer &numer, Buffer &v, Buffer &w, std::size_t d, std::size_t q)
    {
        if constexpr (!Project)
        {
            save(4 * n);
        }
        auto *t = Project ? v.data() : saved.back().values;
        auto *odd = Project ? a.data() : t + 2 * n;
        wide_forward(a.data(), t, odd, d, q);
        if constexpr (Project)
        {
            wide_forward(numer.data(), w.data(), numer.data(), d, q);
        }
        for (std::size_t i = 0; i < 2 * n; i += 2 * d)
        {
            for (std::size_t j = 0; j < d; ++j)
            {
                odd[i + j] = sub(odd[i + j], 2);
            }
        }
        for (std::size_t i = 0; i < 2 * n; i += d)
        {
            auto *den = i < n ? t + 2 * i : odd + 2 * (i - n);
            if constexpr (Project)
            {
                auto *num = i < n ? w.data() + 2 * i : numer.data() + 2 * (i - n);
                split_square<false, true>(den, den + d, d / 2, false, den, den + d, den, num);
                // 次の行を読む前に、変換済みの領域の先頭から出力を詰める。
                if (i)
                {
                    std::copy_n(den, d / 2, t + i / 2);
                    std::copy_n(num, d / 2, w.data() + i / 2);
                }
            }
            else
            {
                split_square<false>(den, den + d, d / 2, false, a.data() + i, a.data() + i + d / 2,
                                    a.data() + i / 2);
            }
        }
        if constexpr (Project)
        {
            std::swap(a, v);
            std::swap(numer, w);
        }
    }

    void wide_reverse(Buffer c, Word *temp, std::size_t d, std::size_t q)
    {
        const auto t = saved.back().values;

        for (std::size_t i = 0; i < 2 * n; i += d)
        {
            half_restore(temp + 2 * i, c.data() + i / 2, t + 2 * i, d);
        }
        upper({temp, 4 * n}, q, 2 * d, false);
        for (std::size_t i = 0; i < n; i += d)
        {
            split_end(temp + 2 * i, temp + 2 * i + d, d, c.data() + i);
        }
    }
    static bool wide(std::size_t d, std::size_t q)
    {
        return d >= 256 && d > 2 * q;
    }
    // d=2 の Q は Y^q + X A(Y)。F Q(-X,Y) の Y の上半分は、
    // 定数列が F の下位 q 項、X の列が -A F の [q,2q) 項に等しい。
    void finish_last(Buffer c) const
    {
        const std::size_t q = n / 2;
        std::copy_n(c.data(), q, c.data() + n);
        forward(c.data() + n, q, 1);
        forward(c.data(), n, 1);
        const Word *z = saved.back().values;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            multiply8(c.data(), c.data(), z, n);
        }
        else
#endif
            for (std::size_t i = 0; i < n; ++i)
            {
                c[i] = product(c[i], z[i]);
            }
        shift_axis(c.data() + q, q, 1, true);
        // product の 2^(-32) と上半分を取り出す 1/2 を合わせて調整。
        const Twiddle half(mul(kRadix, (p + 1) / 2));
        for (std::size_t i = 0; i < q; ++i)
        {
            c[i] = times(sub(c[i + q], c[i]), half);
        }
        for (std::size_t j = q; j > 0;)
        {
            --j;
            c[2 * j + 1] = c[j];
            c[2 * j] = c[n + j];
        }
    }
    template <bool Project>
    void reduce(Coefs g, Buffer &numer, std::size_t columns, bool trim)
    {
        // 先頭 2n 語を縮約に使う。合成では復元時に再利用し、射影では
        // 分子と分母の二つの作業領域を用意して入出力を交互に切り替える。
        Buffer a{storage.get(), 2 * n}, v, w;
        if constexpr (Project)
        {
            v = {storage.get() + 4 * n, 2 * n};
            w = {storage.get() + 6 * n, 2 * n};
        }
        std::fill(a.data() + std::min(n, g.size()), a.data() + n, 0);
        a[0] = 1;
        for (std::size_t i = 1; i < std::min(n, g.size()); ++i)
        {
            a[i] = sub(0, g[i]);
        }
        for (std::size_t d = n; d >= 2; d /= 2)
        {
            // Q_q(y) は y^q が最高次、係数 y^(q-k) は x^ceil(ord(g)*k/q) の倍数。
            // q を columns で打ち切れば、以降は y^q=1 で周回しても低い x 次数に影響しない。
            const auto q = std::min(n / d, columns);
            const bool grow = n / d < columns;
            const auto len = q * d * ((grow || trim) ? 2 : 1);
            if (d == n && d >= 16)
            {
                first_level<Project>(a, numer, g, v, w);
                continue;
            }
            if (grow && wide(d, q))
            {
                wide_layer<Project>(a, numer, v, w, d, q);
                continue;
            }
            if constexpr (!Project)
            {
                // grow なら q=n/2, columns=n。Y^q を除いた一次係数だけを延長。
                if (d == 2 && grow)
                {
                    save(n);
                    Word *z = saved.back().values;
                    for (std::size_t j = 0; j < q; ++j)
                    {
                        z[q + j] = z[j] = a[2 * j + 1];
                    }
                    shift_axis(z + q, q, 1);
                    continue;
                }
            }
            if (grow || trim)
            {
                extend(a, q, d, true);
                if constexpr (Project)
                {
                    extend(numer, q, d, false);
                }
            }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (direct_width(d, len))
            {
                if constexpr (Project)
                {
                    if (d == 8)
                    {
                        direct_project<8>(a.data(), numer.data(), len, v.data());
                    }
                    else if (d == 16)
                    {
                        direct_project<16>(a.data(), numer.data(), len, v.data());
                    }
                    else if (d == 32)
                    {
                        direct_project<32>(a.data(), numer.data(), len, v.data());
                    }
                    else
                    {
                        direct_project<64>(a.data(), numer.data(), len, v.data());
                    }
                }
                else
                {
                    save(len);
                    saved.back().direct = true;
                    direct_layer<false>(d, a.data());
                }
            }
            else
#endif
                if (d == 2)
                bottom<2, Project>(a, numer, len);
            else if (d == 4)
            {
                bottom<4, Project>(a, numer, len);
            }
            else if (d == 8)
            {
                bottom<8, Project>(a, numer, len);
            }
            else
            {
                if constexpr (!Project)
                {
                    save(2 * len);
                }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                if (d <= kTileD && len >= 8 * d && vectorized())
                {
                    if constexpr (Project)
                    {
                        tile_project(a.data(), len, d, numer.data());
                    }
                    else
                    {
                        pair_tile<false>(a.data(), d);
                    }
                }
                else
#endif
                    for (std::size_t i = 0; i < len; i += d)
                    {
                        auto *t = Project ? v.data() : saved.back().values + 2 * i;
                        split_forward(a.data() + i, t, d);
                        if constexpr (Project)
                        {
                            split_forward(numer.data() + i, w.data(), d);
                        }
                        split_square<false, Project>(t, t + d, d / 2, false, a.data() + i,
                                                     a.data() + i + d / 2, a.data() + i / 2, w.data());
                        if constexpr (Project)
                        {
                            std::copy_n(w.data(), d / 2, numer.data() + i / 2);
                        }
                    }
            }
            if (trim && !grow)
            {
                if (d > 2)
                {
                    upper(a, q, d / 2, true);
                }
                if constexpr (Project)
                {
                    upper(numer, q, d / 2, false);
                }
            }
        }
    }

    // m/2 個の係数を上位0で m 点に拡張する。src は a の前半・後半に重なってよい。
    void half_forward(Word *a, const Word *src, std::size_t m) const
    {
        if (m >= 16)
        {
            return x_forward(src, a, m, 1);
        }
        for (std::size_t j = 0; j < m / 2; ++j)
        {
            a[j] = src[j];
        }
        std::fill_n(a + m / 2, m / 2, 0);
        forward(a, m, 1);
    }
    void inverse_product(Row &a, const Row &b, const Row &c, Word *low = nullptr) const
    {
        const auto m = b.size();
        a.resize(m);
        inverse_product(a.data(), b.data(), c.data(), m, low);
    }
    void inverse_product(Word *a, const Word *b, const Word *c, std::size_t m, Word *low) const
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (m >= 8 && vectorized())
        {
            multiply8(a, b, c, m);
        }
        else
#endif
            for (std::size_t i = 0; i < m; ++i)
            {
                a[i] = product(b[i], c[i]);
            }
        if (low && m >= 16)
        {
            return x_backward(a, low, m, 1);
        }
        for (std::size_t k = m / 2, h = 1; k; k /= 2, h *= 2)
        {
            step<true>(a, k, h, inv.data());
        }
        scale(a, m, mul(kRadix, invlength(m)));
        if (low)
        {
            for (std::size_t j = 0; j < m / 2; ++j)
            {
                low[j] = a[j];
            }
        }
    }
    // D = x d/dx。H = H(0) (S/S(0))^t と B = 1/(SH) を同時に精度倍増する。
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    [[gnu::target("avx2")]]
    static void derivative8(Word *dst, const Word *src, std::size_t m)
    {
        auto idx = times(_mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7), pack(Twiddle(kRadix)));
        const auto step = fill(mul(8, kRadix));
        for (std::size_t j = 0; j < m; j += 8)
        {
            put(dst + j, product(load(src + j), idx));
            idx = add(idx, step);
        }
    }
    [[gnu::target("avx2")]]
    static void residual8(Word *r, const Word *s, const Word *ds, const Word *u, Word t, std::size_t m)
    {
        const auto by = pack(Twiddle(t));
        for (std::size_t j = 0; j < m; j += 8)
        {
            const auto v = times(load(ds + j), by);
            put(r + j, product_sum(v, load(u + j), minus(fill(2 * p), load(s + j)), load(r + j)));
        }
    }
    [[gnu::target("avx2")]]
    static void integrate8(Word *dst, const Word *recip, std::size_t m)
    {
        const auto by = pack(Twiddle(kRadix));
        for (std::size_t j = 0; j < m; j += 8)
        {
            put(dst + j, times(product(load(dst + j), load(recip + j)), by));
        }
    }
#endif
    static void derivative(Word *dst, const Word *src, std::size_t m)
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (m >= 8 && vectorized())
        {
            return derivative8(dst, src, m);
        }
#endif
        for (std::size_t j = 0; j < m; ++j)
        {
            dst[j] = mul(src[j], j);
        }
    }
    // S(0)H(0) recip0 = 1。S は最後の段で作業領域に使う。
    void extend_powers(Word *s, Word *h, Word t, Coefs recip, Word recip0)
    {
        if (n == 1)
        {
            return;
        }
        auto *u = storage.get(), *v = u + n, *r = v + n, *g = r + n;
        // B は最終段に達するまでは v の後半を利用できる。
        // 最終段での半幅の変換は入力と出力後半が重なってもよい。
        auto *b = v + n / 2;
        b[0] = recip0;
        for (std::size_t m = 1; m < n; m *= 2)
        {
            auto *f = 2 * m == n ? s : g + 2 * m;
            if (2 * m < n)
            {
                std::copy_n(s, 2 * m, f);
            }
            derivative(g, f, 2 * m);
            forward(f, 2 * m, 1);
            forward(g, 2 * m, 1);
            half_forward(u, h, 2 * m);
            half_forward(v, b, 2 * m);
            // 既知の P について R = e P DS - S DP は x^m の倍数、次数は 3m 未満。
            // P' = P(1+x^m Δ) で D(x^m Δ) = R/(SP)。1/(SP) は相方の低 m 項。
            auto extend_power = [&](Word *a, const Word *p0, const Word *q0, Word e)
            {
                derivative(r, a, m);
                half_forward(r, r, 2 * m);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                if (m >= 4 && vectorized())
                    residual8(r, f, g, p0, e, 2 * m);
                else
#endif
                    for (std::size_t j = 0; j < 2 * m; ++j)
                        r[j] = sub(mul(product(g[j], p0[j]), e), product(f[j], r[j]));
                for (std::size_t k = m, stride = 1; k; k /= 2, stride *= 2)
                    step<true>(r, k, stride, inv.data());
                scale(r + m, m, mul(kRadix, invlength(2 * m)));
                half_forward(r, r + m, 2 * m);
                inverse_product(r, r, q0, 2 * m, r);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                if (m >= 8 && vectorized())
                    integrate8(r, recip.data() + m, m);
                else
#endif
                    for (std::size_t j = 0; j < m; ++j)
                        r[j] = mul(r[j], recip[m + j]);
                half_forward(r, r, 2 * m);
                inverse_product(r, r, p0, 2 * m, a + m);
            };
            extend_power(h, u, v, t);
            if (2 * m < n)
            {
                extend_power(b, v, u, p - 1 - t);
            }
        }
    }

public:
    Row power_unit(Row s, Word t, Coefs recip, Word recip0 = 1)
    {
        if (workspace < 4 * n)
        {
            allocate_words(4 * n);
        }
        s.resize(n);
        Row h(n);
        h[0] = 1;
        extend_powers(s.data(), h.data(), t, recip, recip0);
        return h;
    }

    explicit CompositionGrid(std::size_t size) : n(std::bit_ceil(size))
    {
    }
    // 外側の先頭 k 項を Horner 法で戻す。m=n/2、変換は 2m 点。
    // G/X^r と tail の m 項ずつを畳み込む。m 次以上の項を一方から選ぶ積は
    // 次数 m..width-1 だけ直接加え、両方から選ぶ積は 2m 次以上で不要。
    Row finish_prefix(Row tail, Coefs f, Coefs g, std::size_t precision, std::size_t r, std::size_t k)
    {
        allocate_words();
        const auto m = n / 2;
        Row a(std::max(m, precision - r)), t(n), v(n);
        std::copy_n(g.data() + r, std::min(precision, g.size()) - r, a.data());
        half_forward(t.data(), a.data(), n);
        const bool pairs = k >= (tail.empty() ? 5u : 4u);
        const auto space = std::max(precision, m + (pairs ? 2 * r : r));
        if (tail.empty())
        {
            // 外側が短ければ、最高次項から直接開始する。
            tail.resize(space);
            std::copy_n(a.data(), m, tail.data() + r);
            scale(tail.data() + r, m, f[k]);
            tail[0] = f[--k];
        }
        else
        {
            tail.resize(precision - k * r);
            tail.resize(space);
        }
        // 一度の畳み込みで二項ずつ戻す。A=G/X^r として
        // R' = X^(2r) A²R + X^r f[k-1] A + f[k-2]。
        auto high = [&](const Row &x, const Row &y, std::size_t width)
        {
            for (std::size_t i = m; i < width; ++i)
            {
                for (std::size_t j = 0; j <= i - m; ++j)
                {
                    v[i] = add(v[i], add(mul(x[i - j], y[j]), mul(y[i - j], x[j])));
                }
            }
        };
        Row aa, tt;
        if (pairs)
        {
            inverse_product(v, t, t);
            // A² の先頭 m 項はこの場で再変換できる。補正が必要なときだけ係数も残す。
            if (precision - 2 * r > m)
            {
                high(a, a, precision - 2 * r);
                aa.assign(v.begin(), v.begin() + (precision - 2 * r));
            }
            tt.resize(n);
            half_forward(tt.data(), v.data(), n);
        }
        while (k)
        {
            const auto width = precision - k * r;
            const bool paired = pairs && k % 2 == 0;
            const auto shift = paired ? 2 * r : r;
            half_forward(v.data(), tail.data(), n);
            if (width <= m)
            {
                inverse_product(v, v, paired ? tt : t, tail.data() + shift);
            }
            else
            {
                inverse_product(v, v, paired ? tt : t);
                high(tail, paired ? aa : a, width);
                std::copy_n(v.data(), width, tail.data() + shift);
            }
            if (paired)
            {
                const Twiddle w(f[--k]);
                const auto length = width + r;
                for (std::size_t j = 0; j < r; ++j)
                {
                    tail[r + j] = times(a[j], w);
                }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                if (vectorized())
                {
                    add_scaled(tail.data() + 2 * r, a.data() + r, width, w);
                }
                else
#endif
                    for (std::size_t j = r; j < length; ++j)
                    {
                        tail[r + j] = add(tail[r + j], times(a[j], w));
                    }
            }
            tail[0] = f[--k];
            std::fill(tail.begin() + 1, tail.begin() + r, 0);
        }
        tail.resize(precision);
        for (auto &x : tail)
        {
            x = normalize(x);
        }
        return tail;
    }
    // 呼び側で定数・一次式と狭い格子を処理済み。n>=16 かつ 2<=count<=n/bit_floor(leading)。
    Row compose(Coefs f, Coefs g, std::size_t count, std::size_t leading, std::size_t offset = 0)
    {
        Buffer c;
        const auto full = n / std::bit_floor(leading);
        const auto requested = std::bit_ceil(count);
        const auto columns = requested <= full / 8 ? requested : full;
        const bool trim = columns < full;
        allocate(columns, trim);
        reduce<false>(g, c, columns, trim);
        c = {storage.get(), 2 * n};
        std::fill(c.data() + count, c.data() + columns, 0);
        std::copy_n(f.data() + offset, count, c.data());
        const bool last = columns == n;
        if (last)
        {
            finish_last(c);
            saved.pop_back();
        }
        else
        {
            forward(c.data(), columns, 1);
        }
        for (std::size_t d = last ? 4 : 2; d < n; d *= 2)
        {
            const auto q = n / d;
            auto v = saved.back().values + saved.back().length;
            if (q < columns && wide(d, q))
            {
                wide_reverse(c, v, d, q);
                saved.pop_back();
                continue;
            }
            if (trim && q >= columns)
            {
                extend(c, columns, d / 2, false);
            }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (saved.back().direct)
            {
                direct_layer<true>(d, c.data());
            }
            else
#endif
                if (d == 2)
                bottom_reverse<2>(c);
            else if (d == 4)
            {
                bottom_reverse<4>(c);
            }
            else if (d == 8)
            {
                bottom_reverse<8>(c);
            }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            else if (d <= kTileD && saved.back().length >= 16 * d && vectorized())
            {
                pair_tile<true>(c.data(), d);
            }
#endif
            else
            {
                for (std::size_t i = saved.back().length / 2; i > 0;)
                {
                    i -= d;
                    auto t = saved.back().values + 2 * i;
                    half_restore(v, c.data() + i / 2, t, d);
                    split_end(v, v + d, d, c.data() + i);
                }
            }
            saved.pop_back();
            if (!trim && q >= columns)
            {
                continue;
            }
            upper(c, std::min(q, columns), d, false);
        }
        final_level(c, saved.back().values + saved.back().length);
        saved.pop_back();
        return {c.begin(), c.begin() + n};
    }
    // y^q - x T_q(x,y) = ∏_{w^q=1} (y - V(w x^(1/q)))。
    // T_q = A(x²) + x B(x²) なら T_{2q} = A² - x B² + 2 y^q B。
    // q=n まで T_q の先頭 n/q 項を保持する。
    template <std::size_t D>
    static void small_diagonal(Word *a, std::size_t n)
    {
        constexpr auto offset = std::uint64_t{16} * p * p;
        for (std::size_t i = 0; i < 2 * n; i += D)
        {
            const auto *src = a + i;
            Word row[D / 2];
            for (std::size_t k = 0; k < D / 2; ++k)
            {
                std::uint64_t parts[2]{};
                for (std::size_t j = 0; j < k; ++j)
                {
                    parts[j % 2] += std::uint64_t{src[j]} * src[2 * k - j];
                }
                parts[0] *= 2;
                parts[1] *= 2;
                parts[k % 2] += std::uint64_t{src[k]} * src[k];
                parts[i >= n] += 2 * src[2 * k + 1];
                const auto sum = parts[0] - parts[1] + (parts[0] < parts[1] ? offset : 0);
                row[k] = static_cast<Word>(sum % p);
            }
            std::copy_n(row, D / 2, a + i / 2);
        }
    }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    [[gnu::target("avx2")]]
    void diagonal_tile(Word *a, std::size_t d) const
    {
        alignas(64) Word work[8 * kTileD]{}, temp[16 * kTileD];
        auto *b = temp + 8 * d;
        const auto m = d / 2;
        const auto by = pack(Twiddle(mul(kRadix, invlength(m))));
        for (std::size_t i = 0; i < 2 * n; i += 8 * d)
        {
            for (std::size_t j = 0; j < d; j += 8)
            {
                tile(a + i + j, d, work + 8 * j, 8);
            }
            x_forward(work, temp, d, 8);
            x_forward(work + 8 * m, b, d, 8);
            for (std::size_t j = 0; j < m; ++j)
            {
                const auto x = load(temp + 16 * j), y = load(temp + 16 * j + 8);
                const auto r = load(b + 16 * j), s = load(b + 16 * j + 8);
                put(temp + 8 * j, product(x, y));
                put(b + 8 * j, add(product(x, s), product(y, r)));
            }
            for (std::size_t k = m / 2, h = 8; k > 1; k /= 2, h *= 2)
            {
                step<true>(temp, k, h, inv.data());
                step<true>(b, k, h, inv.data());
            }
            for (std::size_t j = 0; j < m / 2; ++j)
            {
                const auto x = load(temp + 8 * j), y = load(temp + 8 * j + 4 * m);
                const auto z = add(load(b + 8 * j), load(b + 8 * j + 4 * m));
                const auto lo = times(plus(x, y), by);
                const auto hi = times(add(sub(x, y), z), by);
                const auto t = load(work + 16 * j + 8), r = load(work + 16 * j + 8 + 8 * m);
                put(temp + 8 * j, i < n ? add(lo, add(t, t)) : sub(lo, add(t, t)));
                put(temp + 8 * j + 4 * m, i < n ? add(hi, add(r, r)) : sub(hi, add(r, r)));
            }
            for (std::size_t j = 0; j < m; j += 8)
            {
                tile(temp + 8 * j, 8, a + i / 2 + j, m);
            }
        }
    }
    template <bool Wide, bool Project>
    [[gnu::target("avx2")]]
    void half_squares8(const Word *a, const Word *b, std::size_t m, bool neg, Word *lo, Word *hi,
                       Word *num) const
    {
        for (std::size_t j = 0; j < m; j += 8)
        {
            const auto v = load(a + 2 * j), w = load(a + 2 * j + 8);
            auto x = cross<0x88>(v, w), y = cross<0xdd>(v, w);
            if constexpr (Wide)
            {
                auto z = cross<0x88>(load(inv.data() + j), load(inv.data() + j + 4));
                if (neg)
                {
                    z = minus(fill(p), z);
                }
                x = sub(x, z);
                y = add(y, z);
            }
            const auto t = load(b + 2 * j), u = load(b + 2 * j + 8);
            if constexpr (Project)
            {
                auto z = load(num + 2 * j), r = load(num + 2 * j + 8);
                const auto c = cross<0x88>(z, r), e = cross<0xdd>(z, r);
                z = load(num + 2 * m + 2 * j);
                r = load(num + 2 * m + 2 * j + 8);
                const auto f = load(inv.data() + j), g = load(inv.data() + j + 4);
                const Ratio by = {cross<0x88>(f, g), cross<0xdd>(f, g)};
                const auto low = sub(product(c, y), product(e, x));
                const auto high = add(sub(product(c, cross<0xdd>(t, u)), product(e, cross<0x88>(t, u))),
                                      sub(product(cross<0x88>(z, r), y), product(cross<0xdd>(z, r), x)));
                put(num + j, reorder(times<false>(low, by)));
                put(num + 2 * m + j, reorder(times<false>(high, by)));
            }
            put(lo + j, reorder(product(x, y)));
            put(hi + j, reorder(add(product(x, cross<0xdd>(t, u)), product(y, cross<0x88>(t, u)))));
        }
    }
    [[gnu::target("avx2")]]
    static void half_merge8(Word *a, const Word *b, std::size_t h, Word ratio, Word *dst)
    {
        const auto by = pack(Twiddle(ratio));
        for (std::size_t j = 0; j < h; j += 8)
        {
            const auto x = load(a + j), y = load(a + j + h);
            const auto z = add(load(b + j), load(b + j + h));
            put(dst + j, times(plus(x, y), by));
            put(dst + j + h, times(add(sub(x, y), z), by));
        }
    }
#endif
    // 長さ d=2m の T(Z)=A(Z)+Z^m B(Z)。T(Z)T(-Z) の Z^d 未満は
    // A(Z)A(-Z)+Z^m(A(Z)B(-Z)+A(-Z)B(Z)) だけで決まる。
    // どちらも偶数次だけなので、±の評価点を対にして m 点で戻せる。
    template <bool Wide = false>
    void diagonal_product(const Word *src, Word *a, std::size_t d, bool neg = false) const
    {
        const auto m = d / 2;
        auto b = a + d;
        if constexpr (!Wide)
        {
            split_forward(src, a, d);
        }
        split_square<Wide>(a, b, m, neg, a, b, a);
    }
    template <bool Wide, bool Project = false>
    void split_square(const Word *a, const Word *b, std::size_t m, bool neg, Word *lo, Word *hi, Word *dst,
                      Word *num = nullptr) const
    {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (vectorized())
        {
            half_squares8<Wide, Project>(a, b, m, neg, lo, hi, num);
        }
        else
#endif
            for (std::size_t j = 0; j < m; ++j)
            {
                auto x = a[2 * j], y = a[2 * j + 1];
                if constexpr (Wide)
                {
                    const auto z = neg ? p - inv[j].w : inv[j].w;
                    x = sub(x, z);
                    y = add(y, z);
                }
                if constexpr (Project)
                {
                    // 分子は P(Z)Q(-Z) の奇数次。±Z の差を Z で割り、1/2 は逆変換にまとめる。
                    const auto c = num[2 * j], e = num[2 * j + 1];
                    const auto low = sub(product(c, y), product(e, x));
                    const auto high =
                        add(sub(product(c, b[2 * j + 1]), product(e, b[2 * j])),
                            sub(product(num[2 * m + 2 * j], y), product(num[2 * m + 2 * j + 1], x)));
                    num[j] = times(low, inv[j]);
                    num[2 * m + j] = times(high, inv[j]);
                }
                hi[j] = add(product(x, b[2 * j + 1]), product(y, b[2 * j]));
                lo[j] = product(x, y);
            }
        split_end(lo, hi, m, dst);
        if constexpr (Project)
        {
            split_end(num, num + 2 * m, m, num, true);
        }
    }
    void split_end(Word *a, Word *b, std::size_t m, Word *dst, bool half = false) const
    {
        for (std::size_t k = m / 2, h = 1; k > 1; k /= 2, h *= 2)
        {
            step<true>(a, k, h, inv.data());
            step<true>(b, k, h, inv.data());
        }
        // 逆変換の最終段。交差項の低い半分を A(Z)A(-Z) の高い半分へ足す。
        const auto ratio = mul(kRadix, invlength(half ? 2 * m : m));
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (m >= 16 && vectorized())
        {
            return half_merge8(a, b, m / 2, ratio, dst);
        }
#endif
        for (std::size_t j = 0; j < m / 2; ++j)
        {
            const auto x = a[j], y = a[j + m / 2], z = add(b[j], b[j + m / 2]);
            dst[j] = mul(add(x, y), ratio);
            dst[j + m / 2] = mul(add(sub(x, y), z), ratio);
        }
    }
    // 縦長の段では x 変換を先にする。Y^q=s=±1、Z^d=1 として
    // (A(Z)-s/Z)(A(-Z)+s/Z)=A(Z)A(-Z)+s(A(Z)-A(-Z))/Z-1/Z²。
    // 交差項にも B の奇数次の補正が入り、Z^(d-2) に 1 を戻せばよい。
    void wide_diagonal(Buffer &a, Buffer &v, std::size_t d, std::size_t q) const
    {
        wide_forward(a.data(), v.data(), a.data(), d, q);
        for (std::size_t i = 0; i < 2 * n; i += d)
        {
            auto *src = i < n ? v.data() + 2 * i : a.data() + 2 * (i - n);
            diagonal_product<true>(nullptr, src, d, i >= n);
            src[d / 2 - 1] = add(src[d / 2 - 1], 1);
            if (i)
            {
                std::copy_n(src, d / 2, v.data() + i / 2);
            }
        }
        std::swap(a, v);
    }
    Row inverse_diagonal(Coefs g, Word inv_a, Coefs recip)
    {
        allocate_words(5 * n);
        Buffer a{storage.get(), 2 * n}, v{storage.get() + 2 * n, 2 * n};
        const auto used_terms = std::min(n, g.size() - 1);
        std::copy_n(g.data() + 1, used_terms, a.data());
        std::fill(a.begin() + used_terms, a.begin() + n, 0);
        for (std::size_t d = n; d >= 2; d /= 2)
        {
            if (d == n && n >= 16)
            {
                diagonal_product(a.data(), v.data(), n);
                for (std::size_t j = 0; j < n / 2; ++j)
                {
                    const auto y = add(a[2 * j + 1], a[2 * j + 1]);
                    a[j] = add(v[j], y);
                    v[j] = sub(v[j], y);
                }
                std::copy_n(v.data(), n / 2, a.data() + n / 2);
                continue;
            }
            if (d == 2 && n >= 16)
            {
                const auto m = n / 2;
                std::copy_n(a.data(), n, v.data());
                backward(v.data(), m, 2);
                for (std::size_t j = 0; j < m; ++j)
                {
                    a[j] = a[2 * j];
                }
                for (std::size_t j = 0; j < m; ++j)
                {
                    a[j + m] = v[2 * j];
                }
                forward(a.data() + m, m, 1, true);
                inverse_product(a.data(), a.data(), a.data(), n, nullptr);
                for (std::size_t j = 0; j < m; ++j)
                {
                    a[j + m] = add(a[j + m], add(v[2 * j + 1], v[2 * j + 1]));
                }
                break;
            }
            const auto q = n / d;
            if (wide(d, q))
            {
                wide_diagonal(a, v, d, q);
                continue;
            }
            extend(a, q, d, false);
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (direct_width(d, n))
            {
                direct_layer<false, true>(d, a.data());
                continue;
            }
#endif
            if (d == 2)
            {
                small_diagonal<2>(a.data(), n);
            }
            else if (d == 4)
            {
                small_diagonal<4>(a.data(), n);
            }
            else if (d == 8)
            {
                small_diagonal<8>(a.data(), n);
            }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            // d>=1024 では n<=2^18 より q<=256 で、wide の側で処理済み。
            else if (n >= 8 * d && vectorized())
            {
                diagonal_tile(a.data(), d);
            }
#endif
            else
            {
                for (std::size_t i = 0; i < 2 * n; i += d)
                {
                    const auto *src = a.data() + i;
                    diagonal_product(src, v.data(), d);
                    for (std::size_t j = 0; j < d / 2; ++j)
                    {
                        const Word y = add(src[2 * j + 1], src[2 * j + 1]);
                        a[i / 2 + j] = i < n ? add(v[j], y) : sub(v[j], y);
                    }
                }
            }
        }
        if (n < 16)
        {
            backward(a.data(), n, 1);
        }
        Row h(n + 1);
        h[1] = inv_a;
        // S(0)=a^n。H は 1/a から始め、先頭に 0 を残して復元する。
        auto *s = storage.get() + 4 * n;
        std::copy_n(a.data(), n, s);
        extend_powers(s, h.data() + 1, p - recip[n], recip, power(inv_a, n - 1));
        return h;
    }
    Row project(Coefs g, Coefs w, std::size_t degree, std::size_t count, std::size_t leading)
    {
        allocate_words(8 * n);
        Buffer c{storage.get() + 2 * n, 2 * n};
        std::fill_n(c.data(), n, 0);
        std::copy_n(w.data(), std::min(w.size(), degree + 1), c.data() + n - 1 - degree);
        const auto full = n / std::bit_floor(leading);
        const auto requested = std::bit_ceil(count);
        const auto columns = requested <= full / 8 ? requested : full;
        reduce<true>(g, c, columns, columns < full);
        backward(c.data(), columns, 1);
        Row result(columns);
        for (std::size_t i = 0; i < columns; ++i)
        {
            result[i] = normalize(c[columns - 1 - i]);
        }
        return result;
    }
};
} // namespace detail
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

#ifndef SIRKIT_MULTIVARIATE_FPS_COMPOSITION_DEFINED
#define SIRKIT_MULTIVARIATE_FPS_COMPOSITION_DEFINED
namespace detail
{
class MultivariateComposer
{
    using Word = std::uint32_t;
    using Buffer = std::vector<Word>;
    using Input = std::span<const Word>;
    using Shape = std::span<const std::size_t>;
    using Rows = std::vector<Buffer>;
    static constexpr Word kMod = NTT<>::modulus();
    static constexpr std::size_t kLimit = std::size_t{1} << 18;

    NTT<> ntt_;
    Buffer inv_fact_;

    static Word Add(Word a, Word b)
    {
        return std::min(a + b, a + b - kMod);
    }

    static Word Mul(Word a, Word b)
    {
        return static_cast<Word>(static_cast<std::uint64_t>(a) * b % kMod);
    }

    // F(c+z) を z^count で打ち切ってから、係数に階乗を掛けると各導関数の値を得る。
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    // Horner 法で F(c+x) の下位 8K 項をまとめて求める。各段で c 倍と1項のシフトを足す。
    template <int K>
    [[gnu::target("avx2")]]
    static void small_degree_shift(Input f, Word c, Buffer &scaled)
    {
        using G = CompositionGrid;
        using V = G::V;
        const auto multiplier = G::pack(G::Twiddle(c));
        V columns[K] = {};
        for (auto it = f.rbegin(); it != f.rend(); ++it)
        {
            V prev = G::fill(*it % kMod);
            for (std::size_t i = 0; i < K; ++i)
            {
                const V cur = columns[i];
                const V shift = _mm256_permute2x128_si256(prev, cur, 0x21);
                const V lower = _mm256_alignr_epi8(cur, shift, 12);
                columns[i] = G::add(G::times(cur, multiplier), lower);
                prev = cur;
            }
        }
        alignas(32) Word tmp[8 * K];
        for (std::size_t i = 0; i < K; ++i)
        {
            G::put(tmp + i * 8, columns[i]);
        }
        std::copy_n(tmp, scaled.size(), scaled.data());
    }
#endif
    Buffer derivatives(Input f, Word c, std::size_t count)
    {
        // 必要な次数が低ければ、外側の次数に比例する変換と階乗表を省ける。
        const bool horner = c != 0 && count <= 32;
        const auto size = horner ? count : std::max(count, f.size());
        Buffer scaled(horner ? count : f.size());
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        if (horner && f.size() >= 128 && count >= 8 && ntt_avx2_available())
        {
            if (count <= 16)
            {
                small_degree_shift<2>(f, c, scaled);
            }
            else if (count <= 24)
            {
                small_degree_shift<3>(f, c, scaled);
            }
            else
            {
                small_degree_shift<4>(f, c, scaled);
            }
        }
        else
#endif
            if (horner)
        {
            for (auto it = f.rbegin(); it != f.rend(); ++it)
            {
                for (std::size_t j = count - 1; j > 0; --j)
                {
                    scaled[j] = static_cast<Word>((std::uint64_t{c} * scaled[j] + scaled[j - 1]) % kMod);
                }
                scaled[0] = static_cast<Word>((std::uint64_t{c} * scaled[0] + *it) % kMod);
            }
        }
        else
        {
            std::copy(f.begin(), f.end(), scaled.begin());
        }
        inv_fact_.resize(size);
        Word factorial = 1;
        scaled[0] %= kMod;
        for (std::size_t i = 1; i < size; ++i)
        {
            factorial = Mul(factorial, static_cast<Word>(i));
            if (i < scaled.size())
            {
                scaled[i] = Mul(scaled[i], factorial);
            }
        }
        Word inverse = 1;
        for (Word e = kMod - 2; e; e >>= 1)
        {
            if (e & 1)
            {
                inverse = Mul(inverse, factorial);
            }
            factorial = Mul(factorial, factorial);
        }
        for (std::size_t i = size; i > 0; --i)
        {
            inv_fact_[i - 1] = inverse;
            inverse = Mul(inverse, static_cast<Word>(i - 1));
        }
        if (c != 0 && !horner)
        {
            Buffer shift(f.size());
            Word power = 1;
            for (std::size_t i = 0; i < shift.size(); ++i)
            {
                shift[i] = Mul(power, inv_fact_[i]);
                power = Mul(power, c);
            }
            std::reverse(scaled.begin(), scaled.end());
            scaled = ntt_.convolution_normalized(std::move(scaled), std::move(shift));
            scaled.resize(f.size());
            std::reverse(scaled.begin(), scaled.end());
        }
        scaled.resize(count);
        return scaled;
    }

    // 右辺を変えずに積を繰り返す。3軸以下では幅を2d−1に広げても積は元の8倍以内。
    // 右辺は一度だけ変換する。逆変換は幅の下半分だけあればよい。
    class FixedProducts
    {
        using Permutation = std::vector<std::size_t>;
        static Permutation positions(Shape dims, std::size_t n)
        {
            if (dims.size() <= 1)
            {
                return {};
            }
            Permutation index(n);
            std::size_t r = 1, space = 1;
            for (const auto d : dims)
            {
                for (std::size_t j = 1; j < d; ++j)
                {
                    for (std::size_t i = 0; i < r; ++i)
                    {
                        index[j * r + i] = j * space + index[i];
                    }
                }
                r *= d;
                space *= 2 * d - 1;
            }
            return index;
        }
        Permutation index;
        CompositionGrid transform;
        std::span<Word> packed, fixed, work;

        void encode(Input x, std::span<Word> dest)
        {
            if (index.empty())
            {
                std::copy(x.begin(), x.end(), packed.begin());
                std::fill(packed.begin() + x.size(), packed.end(), 0);
            }
            else
            {
                for (std::size_t j = 0; j < x.size(); ++j)
                {
                    packed[index[j]] = x[j];
                }
            }
            transform.half_forward(dest.data(), packed.data(), dest.size());
        }

    public:
        FixedProducts(Shape dims, Input h)
            : index(positions(dims, h.size())), transform(2 * (index.empty() ? h.size() : index.back() + 1))
        {
            const auto len = transform.n;
            transform.allocate_words(2 * len + len / 2);
            fixed = {transform.storage.get(), len};
            work = {fixed.data() + len, len};
            packed = {work.data() + len, len / 2};
            if (!index.empty())
            {
                std::fill(packed.begin(), packed.end(), 0);
            }
            reset(h);
        }
        void reset(Input h)
        {
            encode(h, fixed);
        }
        Buffer multiply(Input x, std::size_t size, bool square = false)
        {
            if (!square)
            {
                encode(x, work);
            }
            transform.inverse_product(work.data(), (square ? fixed : work).data(), fixed.data(), work.size(),
                                      work.data());
            Buffer result(size);
            if (index.empty())
            {
                for (std::size_t j = 0; j < size; ++j)
                {
                    result[j] = CompositionGrid::normalize(work[j]);
                }
            }
            else
            {
                for (std::size_t j = 0; j < size; ++j)
                {
                    result[j] = CompositionGrid::normalize(work[index[j]]);
                }
            }
            return result;
        }
    };

    // 外側の次数が低ければ、内側の冪を16個まで共有したHorner法を使う。
    // 一軸だけを扱うときは、j乗から x^j を外して必要な長さを減らす。
    void blocked(std::span<Word> out, Input a, Input h, std::size_t terms, Shape dims = {})
    {
        const auto width = out.size();
        const std::size_t shift = dims.empty() ? 1 : 0;

        std::size_t group = 2;
        while (group * group < terms)
        {
            ++group;
        }

        FixedProducts product(dims, h);
        Rows powers(group + 1);
        powers[1].assign(h.begin(), h.end());
        for (std::size_t j = 2; j <= group; ++j)
        {
            powers[j] = product.multiply(powers[j - 1], width - shift * j, j == 2);
        }
        if (terms > group + 1)
        {
            product.reset(powers[group]);
        }
        std::vector<std::uint64_t> partial(width);
        Buffer acc;
        std::size_t offset = (terms - 1) / group * group;
        if (offset + 1 == terms)
        {
            const Word scale = Mul(a[offset], inv_fact_[offset]);
            offset -= group;
            for (std::size_t i = shift * group; i < width - shift * offset; ++i)
            {
                partial[i] = Mul(scale, powers[group][i - shift * group]);
            }
        }
        for (;;)
        {
            // 16個未満の積と前の値は uint64_t に収まる。
            const auto size = width - shift * offset;
            partial[0] += Mul(a[offset], inv_fact_[offset]);
            for (std::size_t j = 1; j < std::min(group, terms - offset); ++j)
            {
                const std::uint64_t scale = Mul(a[offset + j], inv_fact_[offset + j]);
                for (std::size_t x = shift * j; x < size; ++x)
                {
                    partial[x] += scale * powers[j][x - shift * j];
                }
            }
            if (offset == 0)
            {
                for (std::size_t x = 0; x < size; ++x)
                {
                    out[x] = static_cast<Word>(partial[x] % kMod);
                }
                return;
            }
            acc.resize(size);
            for (std::size_t x = 0; x < size; ++x)
            {
                acc[x] = static_cast<Word>(partial[x] % kMod);
            }
            acc = product.multiply(acc, size);
            std::fill_n(partial.begin(), shift * group, 0);
            std::copy_n(acc.begin(), size, partial.begin() + shift * group);
            offset -= group;
        }
    }

    // 幅の小さい軸は g=xh として、Horner 法の各積で最低次の x を外へ出す。
    void small(std::span<Word> out, Input a, Input h, Shape tail, std::size_t r, std::size_t terms)
    {
        std::vector<std::size_t> dims(tail.begin(), tail.end());
        dims.push_back(1);
        for (std::size_t j = terms; j-- > 0;)
        {
            if (j + 1 != terms)
            {
                const std::size_t width = out.size() / r - j - 1;
                dims.back() = width;
                const auto part = multivariate_convolution(dims, out.first(width * r), h.first(width * r));
                std::copy(part.begin(), part.end(), out.begin() + r);
            }
            for (std::size_t t = 0; t < r; ++t)
            {
                out[t] = Mul(a[j * r + t], inv_fact_[j]);
            }
        }
    }

    // Q(x,y) = 1 + yB(x,y) から始め、Q(x,y)Q(-x,y) の x² を新しい x とする。
    // P を x の幅、A_j を合成したい多項式の係数として
    // C_j = [y^(P-1-j)] (Σ_i A_i y^(P-1-i))/Q を復元する。求めるのは C_0。
    // x の幅を半減するときの B(-x,y) の変換を復元にも使う。
    class Axis
    {
        // 幅17以上の軸を大きい順に処理する。17^5 が上限を超えるので、処理済みは高々3軸。
        // 通常は高々5色、短縮時もその2倍未満で足りる。
        static_assert(kLimit < 17 * 17 * 17 * 17 * 17);
        static constexpr std::size_t kMaxColors = 9;
        const std::size_t r_, p_, width_;
        CompositionGrid grid_;
        Buffer poly_;

        // y の幅 q=p/d まで折り畳んだ段では ceil(width/q) 桁あればよい。
        // x -> -x が変換の半周期ずれになるよう偶数にそろえる。
        std::size_t active(std::size_t d) const
        {
            return 2 * ((width_ - 1) / (2 * (p_ / d)) + 1);
        }
        std::size_t pitch(std::size_t d) const
        {
            return d == 2 ? 1 : (r_ == 1 ? 2 * d : active(d));
        }

        using View = std::span<Word>;
        using Channels = std::vector<View>;
        std::size_t max_length(Shape tail) const
        {
            std::size_t size = 0;
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                size = std::max(size, plan(tail, pitch(d), q).second);
            }
            return size;
        }

        // 各段に B を保存し、その直後を作業領域にする。
        // 縮約時には未使用の次の段、復元時には使い終えた段と重ねられる。
        // 各色の長さは O(p*r)、色数は定数、段数は log₂(p)。
        void reserve(Shape tail)
        {
            std::size_t count = 0, work = 0;
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                const auto [groups, length] = plan(tail, pitch(d), q);
                count += groups * length;
                work = std::max(work, count + groups * (length / (d == 2 ? 1 : 2)));
            }
            grid_.allocate_words(work);
        }
        static Channels partition(Word *data, std::size_t n, std::size_t length)
        {
            Channels rows;
            rows.reserve(n);
            std::fill_n(data, n * length, Word{});
            for (std::size_t i = 0; i < n; ++i)
            {
                rows.emplace_back(data + i * length, length);
            }
            return rows;
        }
        struct Level
        {
            Channels b;
            std::vector<std::uint8_t> colors;
        };
        std::vector<Level> levels_;

        // 長さを半分にした循環積で、上から回り込む項も色で排除できるか判定する。
        // 使う y の範囲では、回り込む項の y 次数の和は必ず目的より 2q-2 大きい。
        std::pair<std::size_t, std::size_t> plan(Shape tail, std::size_t step, std::size_t q) const
        {
            const auto full = std::bit_ceil(2 * q * r_ * step);
            if (tail.empty())
            {
                return {1, full};
            }
            // step=1 なら x が、q=1 なら最上位の y が繰り上がらない。
            const auto count = tail.size() + 2 - (step == 1) - (q == 1);
            const auto boundaries = tail.size() - (step == 1);
            const auto length = full / 2;
            if ((2 * q - 1) * r_ * step <= length)
            {
                std::size_t delta = 2 * q - 2, gaps = 0;
                for (auto dim : tail)
                {
                    delta += length / step;
                    gaps += length % step != 0;
                    step *= dim;
                }
                // 下位の各境界で、繰り上がりがあれば差は1減る。
                // 周期が桁幅の倍数でなければ、商がさらに1大きいこともある。
                for (auto g = count; g < 2 * count; ++g)
                {
                    const auto offset = delta % g;
                    if (offset > boundaries && offset + gaps < g)
                    {
                        return {g, length};
                    }
                }
            }
            return {count, full};
        }

        using G = CompositionGrid;
        // 蝶演算がブロックをまたがない段は、同じブロック内で続けて処理する。
        static constexpr std::size_t kSlice = 4096;
        void forward(View a, std::size_t groups) const
        {
            const auto len = a.size(), slice = std::min(len, kSlice);
            for (std::size_t h = len / 2; h >= slice; h /= 2)
            {
                G::step<false>(a.data(), len / (2 * h), h, grid_.roots.data(), false);
            }
            for (std::size_t off = 0; off < len; off += slice)
            {
                Word *data = a.data() + off;
                for (std::size_t h = slice / 2; h; h /= 2)
                {
                    G::step<false>(data, slice / (2 * h), h, grid_.roots.data() + off / (2 * h), h == 1);
                }
                // 4色までは値を 2p 未満、5～9色では p 未満に保つ。
                // それぞれ 4(2p)^2, 9p^2 < 4p*2^32 < 2^64 なので積和と上位語が収まる。
                if (groups > 4)
                {
                    for (std::size_t i = 0; i < slice; ++i)
                    {
                        data[i] = G::normalize(data[i]);
                    }
                }
            }
        }
        G::Twiddle inverse(View a, Word radix) const
        {
            const auto len = a.size(), slice = std::min(len, kSlice);
            for (std::size_t off = 0; off < len; off += slice)
            {
                Word *data = a.data() + off;
                for (std::size_t h = 1; h < slice; h *= 2)
                {
                    G::step<true>(data, slice / (2 * h), h, grid_.inv.data() + off / (2 * h));
                }
            }
            for (std::size_t h = slice; h < len; h *= 2)
            {
                G::step<true>(a.data(), len / (2 * h), h, grid_.inv.data());
            }
            // 必要な係数だけを取り出す時に、変換長と積のスケールを補正する。
            return G::Twiddle(G::mul(radix, G::invlength(len)));
        }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
        template <bool Reduce, bool Last>
        [[gnu::target("avx2")]]
        static void products8(Word *dst, std::size_t len, const Channels &b, const Channels &a, std::size_t c,
                              std::size_t off)
        {
            using V = G::V;
            const auto groups = b.size();
            const Word *left[kMaxColors], *right[kMaxColors];
            for (std::size_t i = 0; i < groups; ++i)
            {
                left[i] = b[i].data() + (Reduce ? 2 * off : off);
                right[i] = a[(c + groups - i) % groups].data() + (Reduce ? 2 * off : (Last ? off : off / 2));
            }
            for (std::size_t j = 0; j < len; j += 8)
            {
                V acc0 = _mm256_setzero_si256(), acc1 = acc0;
                for (std::size_t i = 0; i < groups; ++i)
                {
                    V x0, x1, y0, y1;
                    if constexpr (Reduce)
                    {
                        x0 = G::load(left[i] + 2 * j);
                        x1 = G::load(left[i] + 2 * j + 8);
                        y0 = _mm256_srli_epi64(G::load(right[i] + 2 * j), 32);
                        y1 = _mm256_srli_epi64(G::load(right[i] + 2 * j + 8), 32);
                    }
                    else
                    {
                        x0 = G::load(left[i] + j);
                        x1 = _mm256_srli_epi64(x0, 32);
                        if constexpr (Last)
                        {
                            y0 = G::load(right[i] + j);
                            y1 = _mm256_srli_epi64(y0, 32);
                        }
                        else
                        {
                            const auto src = reinterpret_cast<const __m128i *>(right[i] + j / 2);
                            y0 = y1 = _mm256_cvtepu32_epi64(_mm_loadu_si128(src));
                        }
                    }
                    acc0 = _mm256_add_epi64(acc0, _mm256_mul_epu32(x0, y0));
                    acc1 = _mm256_add_epi64(acc1, _mm256_mul_epu32(x1, y1));
                }
                // 法の逆元を掛けて下位32ビットが等しい法の倍数を引く。
                // 積和の上位語を [0,p) に直しておくと、差に p を足した結果は 2p 未満。
                const V q0 = _mm256_mul_epu32(acc0, G::fill(G::kInverse));
                const V q1 = _mm256_mul_epu32(acc1, G::fill(G::kInverse));
                const V t0 = _mm256_mul_epu32(q0, G::fill(kMod));
                const V t1 = _mm256_mul_epu32(q1, G::fill(kMod));
                const V v = G::red(_mm256_blend_epi32(_mm256_srli_epi64(acc0, 32), acc1, 0xaa));
                const V high = _mm256_min_epu32(v, G::minus(v, G::fill(kMod)));
                const V sub = _mm256_blend_epi32(_mm256_srli_epi64(t0, 32), t1, 0xaa);
                V z = G::minus(G::plus(high, G::fill(kMod)), sub);
                if constexpr (Reduce)
                {
                    z = _mm256_permutevar8x32_epi32(z, _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7));
                }
                G::put(dst + j, z);
            }
        }
#endif

        // ビット反転順では x と -x の値が隣り合う。x²の値はその2点で等しい。
        template <bool Reduce, bool Last = false>
        Word product(View out, const Channels &b, const Channels &a, std::size_t c, std::size_t off) const
        {
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            if (G::vectorized())
            {
                products8<Reduce, Last>(out.data(), out.size(), b, a, c, off);
                return G::kRadix;
            }
#endif
            const auto groups = b.size();
            constexpr std::size_t kChunk = 256;
            for (std::size_t base = 0; base < out.size(); base += kChunk)
            {
                const auto part = std::min(kChunk, out.size() - base);
                std::uint64_t sum[kChunk] = {};
                for (std::size_t i = 0; i < groups; ++i)
                {
                    const auto start = base + off;
                    const Word *x = b[i].data() + (Reduce ? 2 * start : start);
                    const Word *y = a[(c + groups - i) % groups].data() +
                                    (Reduce ? 2 * start + 1 : (Last ? start : start / 2));
                    for (std::size_t j = 0; j < part; ++j)
                    {
                        sum[j] +=
                            std::uint64_t{x[Reduce ? 2 * j : j]} * y[Reduce ? 2 * j : (Last ? j : j / 2)];
                    }
                }
                for (std::size_t j = 0; j < part; ++j)
                {
                    out[base + j] = static_cast<Word>(sum[j] % kMod);
                }
            }
            return 1;
        }

        // Q(x,y)Q(-x,y) の偶数次だけを取り出し、x² を次の x にする。
        void reduce(const Level &layer, Buffer &poly, std::size_t d, std::size_t q) const
        {
            const auto &[b, colors] = layer;
            for (std::size_t i = 0; i < poly.size() / 2; ++i)
            {
                const Word z = poly[2 * i];
                poly[i] = Add(z, z);
            }
            std::fill_n(poly.data() + poly.size() / 2, poly.size() / 2, Word{});
            const View result(b.back().data() + b.back().size(), b.front().size() / 2);
            for (std::size_t c = 0; c < b.size(); ++c)
            {
                const auto scale = inverse(result, product<true>(result, b, b, c, 0));
                for (std::size_t i = 0; i < (2 * q - 1) * r_; ++i)
                {
                    if (colors[i] != c)
                    {
                        continue;
                    }
                    const Word *src = result.data() + i * (pitch(d) / 2);
                    Word *dst = poly.data() + (i + r_) * (d / 2);
                    for (std::size_t x = 0; x < active(d) / 2; ++x)
                    {
                        dst[x] = Add(dst[x], G::normalize(G::times(src[x], scale)));
                    }
                }
            }
        }

        // C_j(x) = C′_j(x²) + Σ_i B_i(-x) C′_{j+1+i}(x²)。子の列を逆順にして畳み込む。
        void restore(const Level &layer, Buffer &poly, std::size_t d, std::size_t q) const
        {
            // 子の x を x^2 に置き換えるため、ビット反転順で隣り合う周波数の値が等しい。
            // d=2 なら B(0,y)=0 なので x の係数だけを掛ける。
            const std::size_t step = d == 2 ? 1 : pitch(d) / 2;
            const auto &[b, colors] = layer;
            const auto length = b.front().size();
            auto a = partition(b.back().data() + length, b.size(), length / (d == 2 ? 1 : 2));
            for (std::size_t j = 1; j < 2 * q; ++j)
            {
                for (std::size_t t = 0; t < r_; ++t)
                {
                    const auto row = (2 * q - 1 - j) * r_ + t;
                    std::copy_n(poly.data() + (j * r_ + t) * (d / 2), active(d) / 2,
                                a[colors[row]].data() + row * step);
                }
            }
            for (auto &channel : a)
            {
                forward(channel, b.size());
            }
            // 各色の更新で後から読む別の色を壊さないよう、先に C'(x²) を展開する。
            for (std::size_t i = poly.size() / 2; i-- > 0;)
            {
                poly[2 * i] = poly[i];
                poly[2 * i + 1] = 0;
            }
            // 各周波数で全色を掛け終えたら B は不要。短い区間ずつ上書きして逆変換する。
            // length は2冪なので全区間が同じ長さになり、積のスケールも共通。
            constexpr std::size_t kBatch = 256;
            alignas(64) Word tmp[kMaxColors][kBatch];
            Word radix = 1;
            for (std::size_t off = 0; off < length; off += kBatch)
            {
                const auto part = std::min(kBatch, length - off);
                for (std::size_t c = 0; c < b.size(); ++c)
                {
                    const View dst(tmp[c], part);
                    radix =
                        d == 2 ? product<false, true>(dst, b, a, c, off) : product<false>(dst, b, a, c, off);
                }
                for (std::size_t c = 0; c < b.size(); ++c)
                {
                    std::copy_n(tmp[c], part, b[c].data() + off);
                }
            }
            for (std::size_t c = 0; c < b.size(); ++c)
            {
                const View result = b[c];
                const auto scale = inverse(result, radix);
                for (std::size_t j = q; j-- > 0;)
                {
                    for (std::size_t t = 0; t < r_; ++t)
                    {
                        const auto row_id = (2 * q - 2 - j) * r_ + t;
                        if (colors[row_id] != c)
                        {
                            continue;
                        }
                        if (d == 2)
                        {
                            poly[(j * r_ + t) * 2 + 1] = G::normalize(G::times(result[row_id], scale));
                            continue;
                        }
                        const Word *row = result.data() + row_id * pitch(d);
                        for (std::size_t x = 0; x < active(d); ++x)
                        {
                            Word &v = poly[(j * r_ + t) * d + x];
                            v = Add(v, G::normalize(G::times(row[x], scale)));
                        }
                    }
                }
            }
        }

    public:
        Axis(Input h, Shape tail, std::size_t r, std::size_t width)
            : r_(r), p_(std::bit_ceil(width)), width_(width), grid_(max_length(tail)), poly_(p_ * r_)
        {
            reserve(tail);
            Word *data = grid_.storage.get();
            Buffer &poly = poly_;
            for (std::size_t i = 0; i < h.size(); ++i)
            {
                poly[(i % r_) * p_ + i / r_ + 1] = Add(0, kMod - h[i]);
            }
            for (std::size_t d = p_, q = 1; d > 1; d /= 2, q *= 2)
            {
                const auto [groups, length] = plan(tail, pitch(d), q);
                auto &[b, colors] = levels_.emplace_back();
                b = partition(data, groups, length);
                data += groups * length;
                colors.resize((2 * q - 1) * r_);
                if (groups > 1)
                {
                    // 色は i に各桁までの積で割った商を全て足した剰余。
                    // 1桁進む差分だけ更新し、各行での除算を避ける。
                    std::size_t block = 1, shift = 1;
                    for (auto dim : tail)
                    {
                        for (std::size_t j = 1; j < dim; ++j)
                        {
                            for (std::size_t i = 0; i < block; ++i)
                            {
                                auto v = colors[(j - 1) * block + i] + shift;
                                colors[j * block + i] =
                                    static_cast<std::uint8_t>(v < groups ? v : v - groups);
                            }
                        }
                        block *= dim;
                        shift = (shift * dim + 1) % groups;
                    }
                    for (std::size_t i = r_; i < colors.size(); ++i)
                    {
                        auto v = colors[i - r_] + shift;
                        colors[i] = static_cast<std::uint8_t>(v < groups ? v : v - groups);
                    }
                }
                for (std::size_t i = 0; i < q * r_; ++i)
                {
                    Word *row = b[colors[i]].data() + i * pitch(d);
                    if (d == 2)
                    {
                        row[0] = Add(0, kMod - poly[i * 2 + 1]);
                        continue;
                    }
                    for (std::size_t x = 0; x < active(d); ++x)
                    {
                        Word v = poly[i * d + x];
                        row[x] = (x & 1) ? Add(0, kMod - v) : v;
                    }
                }
                for (auto &channel : b)
                {
                    forward(channel, b.size());
                }
                if (d > 2)
                {
                    reduce(levels_.back(), poly, d, q);
                }
            }
        }

        // 復元で B を上書きするので各 Axis の使用は1回だけ。
        void compose(std::span<Word> out, Input a, Input inv_fact) &&
        {
            Buffer &poly = poly_;
            std::fill_n(poly.data() + out.size(), poly.size() - out.size(), Word{});
            for (std::size_t j = 0; j < out.size() / r_; ++j)
            {
                for (std::size_t t = 0; t < r_; ++t)
                {
                    poly[j * r_ + t] = Mul(a[j * r_ + t], inv_fact[j]);
                }
            }
            std::size_t d = 2;
            for (auto it = levels_.rbegin(); it != levels_.rend(); ++it)
            {
                restore(*it, poly, d, p_ / d);
                d *= 2;
            }
            for (std::size_t i = 0; i < out.size(); ++i)
            {
                out[i] = poly[(i % r_) * p_ + i / r_];
            }
        }
    };

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
    template <bool Subtract>
    [[gnu::target("avx2")]]
    static void rank_zeta(Word *to, const Word *from, std::size_t step)
    {
        const auto p = _mm256_set1_epi32(kMod);
        std::size_t i = 0;
        for (; i + 8 <= step; i += 8)
        {
            auto a = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(to + i));
            auto b = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(from + i));
            if constexpr (Subtract)
            {
                const auto v = _mm256_sub_epi32(a, b);
                a = _mm256_min_epu32(v, _mm256_add_epi32(v, p));
            }
            else
            {
                const auto v = _mm256_add_epi32(a, b);
                a = _mm256_min_epu32(v, _mm256_sub_epi32(v, p));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(to + i), a);
        }
        for (; i < step; ++i)
        {
            to[i] = Add(to[i], Subtract ? kMod - from[i] : from[i]);
        }
    }
    // 18(p−1)^2 < 2^64。18項以内の積和を1回の Montgomery 除算で戻す。
    [[gnu::target("avx2")]]
    static __m256i rank_finish(__m256i lo, __m256i hi, __m256i sum)
    {
        constexpr Word p = kMod;
        const auto modulus = _mm256_set1_epi32(p);
        const auto multiple = _mm256_set1_epi32(2 * p);
        const auto factor = _mm256_set1_epi32(static_cast<int>(Word(2) - p));
        auto q0 = _mm256_mul_epu32(_mm256_mul_epu32(lo, factor), modulus);
        auto q1 = _mm256_mul_epu32(_mm256_mul_epu32(hi, factor), modulus);
        const auto upper = _mm256_blend_epi32(_mm256_srli_epi64(lo, 32), hi, 0xaa);
        const auto correction = _mm256_blend_epi32(_mm256_srli_epi64(q0, 32), q1, 0xaa);
        const auto h = _mm256_min_epu32(upper, _mm256_sub_epi32(upper, multiple));
        auto t = _mm256_add_epi32(_mm256_sub_epi32(h, correction), modulus);
        t = _mm256_min_epu32(t, _mm256_sub_epi32(t, multiple));
        t = _mm256_add_epi32(t, sum);
        t = _mm256_min_epu32(t, _mm256_sub_epi32(t, multiple));
        return _mm256_min_epu32(t, _mm256_sub_epi32(t, modulus));
    }
    // 階数 k と k+1 の畳み込みを同時に計算する。第2式は直前の x を再利用できる。
    // 右側の列がもう1項あるときだけ、最後に x[0] との積を第2式に加える。
    [[gnu::target("avx2")]]
    static void rank_pair(Word *dst, const Word *src, std::size_t pitch, std::size_t width, std::size_t count,
                          bool extend, const Word *x, std::size_t tx, const Word *y, std::size_t ty)
    {
        using V = __m256i;
        for (std::size_t i = 0; i < width; i += 8)
        {
            i = std::min(i, width - 8);
            V lo = _mm256_setzero_si256(), hi = lo, nextlo = lo, nexthi = lo;
            V prev = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i + tx));
            for (std::size_t j = 0; j < count; ++j)
            {
                const auto a = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i - j * tx));
                const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + j * ty));
                const auto bh = _mm256_srli_epi64(b, 32);
                lo = _mm256_add_epi64(lo, _mm256_mul_epu32(a, b));
                hi = _mm256_add_epi64(hi, _mm256_mul_epu32(_mm256_srli_epi64(a, 32), bh));
                nextlo = _mm256_add_epi64(nextlo, _mm256_mul_epu32(prev, b));
                nexthi = _mm256_add_epi64(nexthi, _mm256_mul_epu32(_mm256_srli_epi64(prev, 32), bh));
                prev = a;
            }
            if (extend)
            {
                const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + count * ty));
                nextlo = _mm256_add_epi64(nextlo, _mm256_mul_epu32(prev, b));
                nexthi = _mm256_add_epi64(
                    nexthi, _mm256_mul_epu32(_mm256_srli_epi64(prev, 32), _mm256_srli_epi64(b, 32)));
            }
            const auto val = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i));
            const auto next = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i + pitch));
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i), rank_finish(lo, hi, val));
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i + pitch), rank_finish(nextlo, nexthi, next));
        }
    }
    [[gnu::target("avx2")]]
    static void rank_product(Word *dst, const Word *src, std::size_t width, std::size_t count, const Word *x,
                             std::size_t tx, const Word *y, std::size_t ty)
    {
        using V = __m256i;
        for (std::size_t i = 0; i < width; i += 8)
        {
            i = std::min(i, width - 8);
            auto sum = _mm256_loadu_si256(reinterpret_cast<const V *>(src + i));
            for (std::size_t off = 0; off < count; off += 18)
            {
                V lo = _mm256_setzero_si256(), hi = lo;
                for (std::size_t j = off; j < std::min(count, off + 18); ++j)
                {
                    const auto a = _mm256_loadu_si256(reinterpret_cast<const V *>(x + i - j * tx));
                    const auto b = _mm256_loadu_si256(reinterpret_cast<const V *>(y + i + j * ty));
                    lo = _mm256_add_epi64(lo, _mm256_mul_epu32(a, b));
                    hi = _mm256_add_epi64(
                        hi, _mm256_mul_epu32(_mm256_srli_epi64(a, 32), _mm256_srli_epi64(b, 32)));
                }
                sum = rank_finish(lo, hi, sum);
            }
            _mm256_storeu_si256(reinterpret_cast<V *>(dst + i), sum);
        }
    }
#endif
    static void ranked(std::span<Word> result, Input g, Input dp, Shape dims, Shape order)
    {
        const std::size_t degree = dp.size() - 1, n = g.size();
        struct Column
        {
            std::size_t width, block, lower;
        };
        std::vector<Column> columns;
        // 同じ変数の d-1 個のコピーを用意する。実際に持つのはそのうち p 個を選ぶ状態だけ。
        // 各幅 d は2〜5で d−1≤2log₂ d。積が 2^18 以下なので階数は36以下。
        std::vector<std::uint8_t> rank(n);
        std::vector<std::size_t> pitch(degree + 1);
        Buffer fact(n), inv(n);
        rank[0] = 0;
        fact[0] = inv[0] = 1;
        std::size_t r = 1, left = degree;
        pitch[left] = 1;
        auto inverse = [](Word x)
        {
            Word y = 1;
            for (auto k = kMod - 2; k; k /= 2)
            {
                if (k & 1)
                {
                    y = Mul(y, x);
                }
                x = Mul(x, x);
            }
            return y;
        };
        for (auto d : dims)
        {
            columns.push_back({d, r, degree - left});
            for (std::size_t p = 1; p < d; ++p)
            {
                pitch[--left] = (p + 1) * r;
                const Word scale = inverse(static_cast<Word>(p));
                for (std::size_t i = p * r; i < (p + 1) * r; ++i)
                {
                    rank[i] = static_cast<std::uint8_t>(rank[i - r] + 1);
                    fact[i] = Mul(fact[i - r], static_cast<Word>(p));
                    inv[i] = Mul(inv[i - r], scale);
                }
            }
            r *= d;
        }
        auto padding = [](std::size_t stride)
        {
            return stride % 128 ? stride : stride + 16;
        };
        const auto zeta = [&]<bool subtract>(Word *a, std::size_t size, std::size_t axes)
        {
            for (std::size_t i = 0; i < axes; ++i)
            {
                auto [d, step, below] = columns[subtract ? axes - 1 - i : i];
                if (!subtract && i + 1 == axes)
                {
                    --d;
                }
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                const bool simd = step >= 8 && ntt_avx2_available();
#endif
                for (std::size_t block = 0; block < size; block += d * step)
                {
                    for (std::size_t t = 1; t < d; ++t)
                    {
                        const auto phase = subtract ? d - t : t;
                        for (std::size_t u = phase; u < d; ++u)
                        {
                            const auto p = subtract ? u : d - 1 - u + t;
                            const auto low = rank[block] + (subtract ? p : p - phase);
                            const auto high = rank[block] + below + (subtract ? d - 1 : p - 1);
                            for (std::size_t k = low; k <= high; ++k)
                            {
                                auto to = a + padding(size) * k + block + p * step;
                                auto from = to - step;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                                if (simd)
                                {
                                    rank_zeta<subtract>(to, from, step);
                                    continue;
                                }
#endif
                                for (std::size_t j = 0; j < step; ++j)
                                {
                                    to[j] = Add(subtract ? kMod - from[j] : from[j], to[j]);
                                }
                            }
                        }
                    }
                }
            }
        };
        // 高階の導関数から順に不要になるので、その領域を次の軸の h に割り当てる。
        std::size_t count = 0;
        for (std::size_t i = 0; i <= degree; ++i)
        {
            pitch[i] = padding(pitch[i]);
            count += pitch[i] * (degree + 1 - i);
        }
        std::size_t capacity = count;
        for (auto [d, step, below] : columns)
        {
            const auto added = padding((d - 1) * step) * (below + d - 1);
            capacity = std::max(capacity, count + added);
            for (std::size_t i = 0; i + 1 < d; ++i)
            {
                count -= pitch[degree - below - i] * (below + i + 1);
            }
        }
        auto storage = CompositionGrid::make_storage(capacity, false);
        std::vector<Word *> values(degree + 1);
        Word *next = storage.get();
        for (std::size_t i = 0; i <= degree; ++i)
        {
            values[i] = next;
            next += pitch[i] * (degree + 1 - i);
            for (std::size_t j = 1; j <= degree - i; ++j)
            {
                values[i][pitch[i] * j] = 0;
            }
            values[i][0] = dp[i];
        }
        for (std::size_t axis = 0; axis < columns.size(); ++axis)
        {
            auto [d, step, below] = columns[axis];
            const auto size = (d - 1) * step;
            bool vector = false;
#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
            vector = step >= 8 && ntt_avx2_available();
#endif
            const auto scale = vector ? Word((std::uint64_t{1} << 32) % kMod) : Word(1);
            const auto jump = padding(size);
            std::span<Word> h(next, jump * (below + d - 1));
            std::fill(h.begin(), h.end(), Word{});
            for (std::size_t i = 0; i < size; ++i)
            {
                h[jump * rank[i] + i] = Mul(Mul(g[order[i + step]], fact[i + step]), scale);
            }
            zeta.template operator()<false>(h.data(), size, axis + 1);
            for (std::size_t p = 1; p < d; ++p)
            {
                const auto offset = (p - 1) * step;
                for (std::size_t u = 0; u <= degree - below - p; ++u)
                {
                    auto a = values[u] + offset;
                    std::copy_n(a, step, a + step);
                    const auto lhs = values[u + 1] + offset;

#if defined(SIRKIT_NTT_SIMD_DETAIL_DEFINED) && !defined(SIRKIT_DISABLE_SIMD)
                    if (vector)
                    {
                        constexpr std::size_t kBatch = 32;
                        for (std::size_t off = 0; off < step; off += kBatch)
                        {
                            const auto width = std::min(kBatch, step - off);
                            const auto i = (width < 8 ? step - 8 : off);
                            auto block = rank.data() + i;
                            std::uint8_t mn = block[0], mx = mn;
                            for (std::size_t j = 0; j < std::max<std::size_t>(8, width); ++j)
                            {
                                mn = std::min(mn, block[j]);
                                mx = std::max(mx, block[j]);
                            }
                            const auto hi = mx + p - 1;
                            const auto lo = u == 0 ? mn + p - 1 : 0;
                            for (std::size_t k = 0; k < degree - u; ++k)
                            {
                                auto low = a + pitch[u] * (k + 1) + i;
                                if (k < lo)
                                {
                                    std::fill_n(low + step, std::max<std::size_t>(8, width), 0);
                                    continue;
                                }
                                const auto top = std::min(k, hi);
                                // 共通の積を17項以内にすると、追加の1項を含めても18項以内。
                                if (k + 1 < degree - u && top < 17)
                                {
                                    rank_pair(low + step, low, pitch[u], std::max<std::size_t>(8, width),
                                              top + 1, k < hi, lhs + pitch[u + 1] * k + i, pitch[u + 1],
                                              h.data() + offset + i, jump);
                                    ++k;
                                    continue;
                                }
                                rank_product(low + step, low, std::max<std::size_t>(8, width), top + 1,
                                             lhs + pitch[u + 1] * k + i, pitch[u + 1], h.data() + offset + i,
                                             jump);
                            }
                        }
                        continue;
                    }
#endif
                    constexpr std::size_t group = 32;
                    for (std::size_t i = 0; i < step; i += group)
                    {
                        const auto chunk = std::min(step - i, group);
                        std::uint8_t mn = rank[i], mx = mn;
                        for (std::size_t j = 0; j < chunk; ++j)
                        {
                            mn = std::min(mn, rank[i + j]);
                            mx = std::max(mx, rank[i + j]);
                        }
                        const auto hi = mx + p - 1;
                        const auto lo = u == 0 ? mn + p - 1 : 0;
                        for (std::size_t k = 0; k < degree - u; ++k)
                        {
                            auto low = a + pitch[u] * (k + 1);
                            if (k < lo)
                            {
                                std::fill_n(low + step + i, chunk, 0);
                                continue;
                            }
                            const auto top = std::min(k, hi);
                            std::uint64_t tmp[group];
                            for (std::size_t t = 0; t < chunk; ++t)
                            {
                                tmp[t] = low[i + t];
                            }
                            for (std::size_t j = 0; j <= top; ++j)
                            {
                                if (j == 18)
                                {
                                    for (std::size_t t = 0; t < chunk; ++t)
                                    {
                                        tmp[t] %= kMod;
                                    }
                                }
                                const auto x = lhs + pitch[u + 1] * (k - j) + i,
                                           y = h.data() + jump * j + offset + i;
                                for (std::size_t t = 0; t < chunk; ++t)
                                {
                                    tmp[t] += std::uint64_t(x[t]) * y[t];
                                }
                            }
                            for (std::size_t t = 0; t < chunk; ++t)
                            {
                                low[step + i + t] = static_cast<Word>(tmp[t] % kMod);
                            }
                        }
                    }
                }
                next = values.back();
                values.pop_back();
            }
        }
        auto &all = values.front();
        zeta.template operator()<true>(all, n, columns.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            result[order[i]] = Mul(all[pitch[0] * rank[i] + i], inv[i]);
        }
    }

public:
    Buffer run(Shape dims, Input f, Input g)
    {
        if (f.size() > kLimit)
        {
            throw std::length_error("multivariate_fps_compose: outer exceeds 2^18");
        }
        std::vector<std::pair<std::size_t, std::size_t>> axes;
        std::size_t n = 1, count = 1;
        for (auto width : dims)
        {
            if (width == 0)
            {
                throw std::invalid_argument("multivariate_fps_compose: zero dimension");
            }
            if (width > kLimit / n)
            {
                throw std::length_error("multivariate_fps_compose: product exceeds 2^18");
            }
            if (width > 1)
            {
                axes.emplace_back(width, n);
            }
            n *= width;
            count += width - 1;
        }
        if (g.size() != n)
        {
            throw std::invalid_argument("multivariate_fps_compose: inner size mismatch");
        }
        Buffer result(n);
        const Word c = g.front() % kMod;
        if (c == 0)
        {
            f = f.first(std::min(count, f.size()));
        }
        while (!f.empty() && f.back() % kMod == 0)
        {
            f = f.first(f.size() - 1);
        }
        if (f.empty())
        {
            return result;
        }
        if (f.size() <= 2)
        {
            if (f.size() == 2)
            {
                for (std::size_t i = 0; i < n; ++i)
                {
                    result[i] = Mul(f[1], g[i]);
                }
            }
            result[0] = Add(result[0], f.front() % kMod);
            return result;
        }
        const auto nonzero = [](Word value)
        {
            return value % kMod != 0;
        };
        const auto term = std::find_if(g.begin() + 1, g.end(), nonzero);
        if (term == g.end())
        {
            for (std::size_t i = f.size(); i-- > 0;)
            {
                result[0] = static_cast<Word>((std::uint64_t{c} * result[0] + f[i]) % kMod);
            }
            return result;
        }
        // G-c が単項式なら、各変数で最初に消える冪までを直接計算する。
        const auto other = std::find_if(term + 1, g.end(), nonzero);
        if (other == g.end())
        {
            const auto stride = static_cast<std::size_t>(term - g.begin());
            auto terms = f.size();
            for (auto [width, step] : axes)
            {
                if (auto j = (stride / step) % width)
                {
                    terms = std::min(terms, 1 + (width - 1) / j);
                }
            }
            // c = 0 ならテイラーシフトも階乗表も不要。
            const auto dp = c == 0 ? Buffer{} : derivatives(f, c, terms);
            Word power = 1;
            for (std::size_t i = 0; i < terms; ++i)
            {
                const auto coeff = c == 0 ? f[i] : Mul(dp[i], inv_fact_[i]);
                result[i * stride] = Mul(coeff, power);
                power = Mul(power, *term);
            }
            return result;
        }
        // 全ての非定数項の総次数が上限の半分を超えれば (G-c)^2=0。
        const auto high = [&](std::size_t j)
        {
            std::size_t degree = 0;
            for (auto [width, step] : axes)
            {
                degree += j / step % width;
            }
            return 2 * degree >= count;
        };
        auto cursor = term;
        while (cursor != g.end() && high(static_cast<std::size_t>(cursor - g.begin())))
        {
            cursor = std::find_if(cursor + 1, g.end(), nonzero);
        }
        if (cursor == g.end())
        {
            const auto dp = derivatives(c == 0 ? f.first(2) : f, c, 2);
            result[0] = dp[0];
            for (std::size_t j = 1; j < n; ++j)
            {
                result[j] = Mul(dp[1], g[j]);
            }
            return result;
        }
        Buffer dp = derivatives(f, c, count);
        if (std::none_of(dp.begin() + 1, dp.end(),
                         [](Word v)
                         {
                             return v != 0;
                         }))
        {
            result[0] = dp.front();
            return result;
        }
        std::sort(axes.begin(), axes.end(),
                  [](const auto &a, const auto &b)
                  {
                      return a.first > b.first;
                  });
        // 軸の幅が十分に広く F が短いときは、全変数の冪をまとめて計算する。
        if (axes.size() >= 2 && axes.size() <= 3 && axes.back().first >= 16 &&
            f.size() <= (axes.size() == 2 && axes.back().first >= 64 ? 96 : 48))
        {
            Buffer h(n);
            for (std::size_t i = 1; i < n; ++i)
            {
                h[i] = g[i] % kMod;
            }
            blocked(result, dp, h, std::min(count, f.size()), dims);
            return result;
        }
        // 先に処理した軸を下位桁に集める。order は元の配列への添字。
        std::vector<std::size_t> order(n), shape;
        std::size_t r = 1;
        for (auto [width, step] : axes)
        {
            for (std::size_t j = 1; j < width; ++j)
            {
                for (std::size_t i = 0; i < r; ++i)
                {
                    order[j * r + i] = order[i] + step * j;
                }
            }
            r *= width;
        }

        if (n >= 81 && (axes.front().first <= 4 || (axes.front().first == 5 && f.size() > 8)))
        {
            for (auto axis : axes)
            {
                shape.push_back(axis.first);
            }
            ranked(result, g, dp, shape, order);
            return result;
        }
        r = 1;
        for (const auto &axis : axes)
        {
            const auto width = axis.first;
            // dp[u*r+i] は、未処理の変数を 0 とした F^(u)(G) の係数 i。
            // 今回の変数 x を戻すとき、G の増分を x*h と書く。
            count -= width - 1;
            const auto block = r * width;
            Buffer h(block - r), next(count * block);
            for (std::size_t i = r; i < block; ++i)
            {
                h[i - r] = g[order[i]] % kMod;
            }
            if (std::none_of(h.begin() + 1, h.end(),
                             [](Word v)
                             {
                                 return v != 0;
                             }))
            {
                Word power = 1;
                for (std::size_t m = 0; m < width; ++m)
                {
                    const Word scale = Mul(power, inv_fact_[m]);
                    for (std::size_t u = 0; u < count; ++u)
                    {
                        for (std::size_t i = 0; i < r; ++i)
                        {
                            next[(u * width + m) * r + i] = Mul(dp[(u + m) * r + i], scale);
                        }
                    }
                    power = Mul(power, h.front());
                }
            }
            else
            {
                const auto u = std::min(f.size(), count) - 1;
                auto out = std::span(next).subspan(u * block, block);
                auto a = Input(dp).subspan(u * r, block);
                const auto terms = std::min(width, f.size() - u);
                if (u + 1 == f.size())
                {
                    std::copy_n(a.data(), r, out.data());
                }
                else if (r == 1 && width >= 32 && terms <= 20)
                {
                    blocked(out, a, h, terms);
                }
                else if (r == 1 && width >= 32)
                {
                    const auto leading =
                        1 + static_cast<std::size_t>(std::find_if(h.begin(), h.end(), nonzero) - h.begin());
                    const auto m = std::min(terms, 1 + (width - 1) / leading);
                    Buffer outer(m), inner(width);
                    for (std::size_t j = 0; j < m; ++j)
                    {
                        outer[j] = Mul(a[j], inv_fact_[j]);
                    }
                    std::copy_n(h.data(), width - 1, inner.data() + 1);
                    if (m == 2)
                    {
                        out[0] = outer[0];
                        for (std::size_t j = leading; j < width; ++j)
                        {
                            out[j] = Mul(outer[1], inner[j]);
                        }
                    }
                    else if (width - std::bit_floor(width - 1) <= leading)
                    {
                        const auto reduced = width - leading;
                        auto tail = CompositionGrid(reduced).compose(outer, inner, m - 1, leading, 1);
                        tail.resize(reduced);
                        auto product = ntt_.convolution_normalized(std::move(tail),
                                                                   {inner.begin() + leading, inner.end()});
                        out[0] = outer[0];
                        std::copy_n(product.data(), reduced, out.data() + leading);
                    }
                    else
                    {
                        const auto poly = CompositionGrid(width).compose(outer, inner, m, leading);
                        std::copy_n(poly.data(), width, out.data());
                    }
                }
                else if (width <= 16 || terms <= 8 || (terms <= 16 && r == 1))
                {
                    small(out, a, h, shape, r, terms);
                }
                else
                {
                    Axis(h, shape, r, width).compose(out, a, inv_fact_);
                }
                if (u > 0)
                {
                    // 合成は最も高い階数で1回だけ。残りは連鎖律で各1回の積に帰着する。
                    shape.push_back(width - 1);
                    Buffer inverse(width);
                    Word fac = 1;
                    for (std::size_t j = 1; j < width; ++j)
                    {
                        inverse[j] = Mul(inv_fact_[j], fac);
                        fac = Mul(fac, static_cast<Word>(j));
                        for (std::size_t i = 0; i < r; ++i)
                        {
                            Word &v = h[(j - 1) * r + i];
                            v = Mul(v, static_cast<Word>(j));
                        }
                    }
                    auto descend = [&](auto &&apply)
                    {
                        for (std::size_t k = u; k-- > 0;)
                        {
                            auto cur = std::span(next).subspan(k * block, block);
                            std::copy_n(dp.data() + k * r, r, cur.data());
                            const auto part = apply(Input(next).subspan((k + 1) * block, block - r));
                            for (std::size_t j = 1; j < width; ++j)
                            {
                                for (std::size_t i = 0; i < r; ++i)
                                {
                                    cur[j * r + i] = Mul(part[(j - 1) * r + i], inverse[j]);
                                }
                            }
                        }
                    };
                    if (shape.size() <= 3 && block >= 256)
                    {
                        FixedProducts plan(shape, h);
                        descend(
                            [&](Input input)
                            {
                                return plan.multiply(input, input.size());
                            });
                    }
                    else
                    {
                        descend(
                            [&](Input input)
                            {
                                return multivariate_convolution(shape, h, input);
                            });
                    }
                    shape.pop_back();
                }
            }
            shape.push_back(width);
            r = block;
            dp = std::move(next);
        }
        for (std::size_t i = 0; i < n; ++i)
        {
            result[order[i]] = dp[i];
        }
        return result;
    }
};
} // namespace detail

inline std::vector<std::uint32_t> multivariate_fps_compose(std::span<const std::size_t> dimensions,
                                                           std::span<const std::uint32_t> outer,
                                                           std::span<const std::uint32_t> inner)
{
    return detail::MultivariateComposer{}.run(dimensions, outer, inner);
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
    std::size_t m, k;
    verify_in >> m;
    std::vector<std::uint32_t> outer(m);
    for (auto &value : outer)
    {
        verify_in >> value;
    }
    verify_in >> k;
    std::vector<std::size_t> dimensions(k);
    std::size_t n = 1;
    for (auto &width : dimensions)
    {
        verify_in >> width;
        n *= width;
    }
    std::vector<std::uint32_t> inner(n);
    for (auto &value : inner)
    {
        verify_in >> value;
    }
    const auto c = sirkit::multivariate_fps_compose(dimensions, outer, inner);
    for (std::size_t i = 0; i < n; ++i)
    {
        verify_out << c[i] << (i + 1 == n ? '\n' : ' ');
    }
}
