#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 220ab065b392307f5cc8de74400f63b0de3affba9dbdce76092648caeee8962d
// Verify: https://atcoder.jp/contests/arc228/tasks/arc228_e
// Submission: https://atcoder.jp/contests/arc228/submissions/81752646

// Library: Math/Tridiagonal_Matrix_Power.cpp
// SPDX-License-Identifier: CC0-1.0
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/tridiagonal_matrix_power.md
// 参考（三重対角行列の余因子と転置分割統治）: https://atcoder.jp/contests/arc228/editorial/24856
//
// API一覧
// tridiagonal_power_first_column(exponent,lower,diagonal,upper): 三重対角行列を累乗し、第0列を法998244353で返す。
// n=diagonal.size()、下・上対角の長さはmax(0,n-1)。lower[i]=T[i+1][i]、upper[i]=T[i][i+1]。
// 係数は負のint64_tも可。指数はuint64_t。空行列なら空の列、空でなく指数0なら第0単位ベクトル。
// s=min(n,exponent+1)が2^20以下。長さ不一致はinvalid_argument、上限超過はlength_error。
// O(n+s log(s+1)(log(s+1)+log(exponent+2)))時間、O(n+s(log(s+1)+log(exponent+2)))領域。
//
// [同梱の連続線形漸化式]
// consecutive_linear_recurrence(initial, coefficients, first, count): 法998244353で第first項から連続count項を返す。
// 両入力の長さdは等しく、a_i=Σ_j c_j*a_(i−j−1) (0≤j<d、i≥d)。各係数は剰余に直す。
// count=0なら空、d=0なら0列。最後の添字がuint64_tを超える場合はoverflow_error。
// NTT用の上限はd+count≤2^22（count>0のとき）。超過はlength_error、通常版で長さ不一致はinvalid_argument。
// O(d log(d+1) log(first+2)+(d+count) log(d+count+1))時間、O(d log(first+2)+count)領域。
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

#ifndef SIRKIT_CONSECUTIVE_LINEAR_RECURRENCE_DEFINED
#define SIRKIT_CONSECUTIVE_LINEAR_RECURRENCE_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
using ConsecutiveCoefficients = std::vector<std::uint32_t>;
inline constexpr auto kConsecutiveRecurrenceMod = NTT<>::modulus();

inline std::uint32_t ConsecutiveSubtract(std::uint32_t a, std::uint32_t b)
{
    return a >= b ? a - b : a + kConsecutiveRecurrenceMod - b;
}

inline void CheckConsecutiveRecurrenceSize(std::size_t order, std::size_t count)
{
    constexpr auto kLimit = NTT<>::max_length() / 2;
    if (order > kLimit || count > kLimit - order)
    {
        throw std::length_error("consecutive_linear_recurrence: NTT size limit");
    }
}

inline ConsecutiveCoefficients ConsecutiveReciprocalPrefix(std::span<const std::uint32_t> q,
                                                           std::size_t count, NTT<> &ntt)
{
    ConsecutiveCoefficients inverse{1};
    for (std::size_t known = 1; known < count;)
    {
        const auto next = std::min(count, 2 * known);
        const auto prefix = q.first(std::min(q.size(), next));
        auto correction = ntt.convolution_normalized({prefix.begin(), prefix.end()}, inverse);
        correction.resize(next);
        correction.erase(correction.begin(), correction.begin() + known);
        for (auto &value : correction)
        {
            value = ConsecutiveSubtract(0, value);
        }
        // G←G(2−QG)。下位known項は既知なので、補正の高位部分だけとGを畳み込む。
        const auto high = ntt.convolution_normalized(inverse, std::move(correction));
        inverse.resize(next);
        std::copy_n(high.begin(), next - known, inverse.begin() + known);
        known = next;
    }
    return inverse;
}

inline void ConsecutiveFromTransform(ConsecutiveCoefficients &filter, std::span<const std::uint32_t> transformed,
                                     NTT<> &ntt)
{
    filter.resize(transformed.size());
    ntt.transform(filter);
    for (std::size_t i = 0; i < filter.size(); ++i)
    {
        filter[i] = static_cast<std::uint32_t>(std::uint64_t{filter[i]} * transformed[i] % kConsecutiveRecurrenceMod);
    }
    ntt.transform(filter, true);
}

inline ConsecutiveCoefficients ConsecutiveReciprocalSlice(ConsecutiveCoefficients q, std::uint64_t first,
                                                          std::size_t count, NTT<> &ntt)
{
    const auto degree = q.size() - 1;
    if (degree == 0)
    {
        ConsecutiveCoefficients result(count);
        result[0] = static_cast<std::uint32_t>(first == 0);
        return result;
    }
    if (first <= degree)
    {
        const auto start = static_cast<std::size_t>(first);
        auto result = ConsecutiveReciprocalPrefix(q, start + count, ntt);
        result.erase(result.begin(), result.begin() + start);
        return result;
    }

    ConsecutiveCoefficients even((q.size() + 1) / 2), odd(q.size() / 2);
    for (std::size_t j = 0; j < q.size(); j += 2)
    {
        even[j / 2] = q[j];
    }
    for (std::size_t j = 1; j < q.size(); j += 2)
    {
        odd[j / 2] = ConsecutiveSubtract(0, q[j]);
    }
    // Q(x)Q(-x)=R(x²)。R(z)=even²−z*odd² を半分の長さの二乗で求める。
    auto norm = ntt.square(even);
    norm.resize(q.size());
    const auto odd_square = ntt.square(odd);
    for (std::size_t j = 0; j < odd_square.size(); ++j)
    {
        norm[j + 1] = ConsecutiveSubtract(norm[j + 1], odd_square[j]);
    }
    ConsecutiveCoefficients{}.swap(q);

    const auto distance = first - degree;
    const auto first_half = distance / 2 + distance % 2;
    const auto last_half = (first + (count - 1)) / 2;
    const auto count_half = static_cast<std::size_t>(last_half - first_half + 1);
    auto center = ConsecutiveReciprocalSlice(std::move(norm), first_half, count_half, ntt);

    // 1/Q=Q(-x)/R(x²) を偶数・奇数に分けて復元する。
    // 各抽出位置は該当filterの次数以上なので、低次へ回り込む巡回畳み込みでも値が変わらない。
    center.resize(std::bit_ceil(count_half));
    ntt.transform(center);
    ConsecutiveFromTransform(even, center, ntt);
    ConsecutiveFromTransform(odd, center, ntt);
    ConsecutiveCoefficients result(count);
    for (std::size_t j = 0; j < count; ++j)
    {
        const auto index = first + j;
        result[j] = ((index & 1) == 0 ? even : odd)[static_cast<std::size_t>(index / 2 - first_half)];
    }
    return result;
}
} // namespace reinsirk::detail

inline std::vector<std::uint32_t> consecutive_linear_recurrence(
    std::span<const std::uint32_t> initial, std::span<const std::uint32_t> coefficients,
    std::uint64_t first, std::size_t count)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (initial.size() != coefficients.size())
    {
        throw std::invalid_argument("consecutive_linear_recurrence: size mismatch");
    }
#endif
    if (count == 0)
    {
        return {};
    }
    if (count - 1 > std::numeric_limits<std::uint64_t>::max() - first)
    {
        throw std::overflow_error("consecutive_linear_recurrence: index overflow");
    }
    const auto order = initial.size();
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckConsecutiveRecurrenceSize(order, count);
    if (order == 0)
    {
        return std::vector<std::uint32_t>(count);
    }
    const auto last = first + (count - 1);
    constexpr auto kMod = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::kConsecutiveRecurrenceMod;
    if (last < order)
    {
        const auto requested = initial.subspan(static_cast<std::size_t>(first), count);
        std::vector<std::uint32_t> result;
        result.reserve(count);
        for (const auto value : requested)
        {
            result.push_back(value % kMod);
        }
        return result;
    }

    std::vector<std::uint32_t> denominator(order + 1);
    denominator[0] = 1;
    for (std::size_t i = 0; i < order; ++i)
    {
        denominator[i + 1] = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConsecutiveSubtract(0, coefficients[i] % kMod);
    }
    while (denominator.size() > 1 && denominator.back() == 0)
    {
        denominator.pop_back();
    }
    NTT<> ntt;
    auto numerator = ntt.convolution(std::vector(initial.begin(), initial.end()), denominator);
    numerator.resize(order);
    const auto window_start = first - std::min(first, static_cast<std::uint64_t>(order - 1));
    const auto window_count = static_cast<std::size_t>(last - window_start + 1);
    auto window = /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::ConsecutiveReciprocalSlice(std::move(denominator), window_start, window_count, ntt);
    auto series = ntt.convolution_normalized(std::move(numerator), std::move(window));
    const auto start = static_cast<std::size_t>(first - window_start);
    return {series.begin() + start, series.begin() + start + count};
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

#ifndef SIRKIT_TRIDIAGONAL_MATRIX_POWER_DEFINED
#define SIRKIT_TRIDIAGONAL_MATRIX_POWER_DEFINED

namespace detail
{
inline constexpr std::uint32_t kTridiagonalPowerMod = kConsecutiveRecurrenceMod;
inline constexpr std::size_t kTridiagonalLimit = std::size_t{1} << 20;

inline std::uint32_t TridiagonalResidue(std::int64_t value)
{
    const auto residue = value % kTridiagonalPowerMod;
    return static_cast<std::uint32_t>(residue < 0 ? residue + kTridiagonalPowerMod : residue);
}

inline std::uint32_t TridiagonalMultiply(std::uint32_t a, std::uint32_t b)
{
    return static_cast<std::uint32_t>(std::uint64_t{a} * b % kTridiagonalPowerMod);
}

inline std::uint32_t TridiagonalAdd(std::uint32_t a, std::uint32_t b)
{
    const auto value = a + b;
    return value >= kTridiagonalPowerMod ? value - kTridiagonalPowerMod : value;
}

class TridiagonalContinuants
{
    using Word = std::uint32_t;
    using Polynomial = std::vector<Word>;
    using Coefficients = std::span<const Word>;
    using Column = std::span<Word>;
    static constexpr std::size_t kBlock = 64;
    static constexpr std::size_t kTiny = 8;

    // 下対角を 1 にそろえた後の主対角が -d、上対角が -p。
    // I-zT の右下の小行列式 Q_i と z Q_{i+1} を組にすると、各行の遷移は [[1+d z,p z],[z,0]]。
    struct Factor
    {
        Word d, p;
    };
    // 2 行 2 列を行優先で格納する。transformed なら各成分は NTT で得た評価値。
    struct Matrix
    {
        std::array<Polynomial, 4> terms;
        bool transformed{};
    };

    std::vector<Factor> factors_;
    std::vector<Matrix> right_; // 係数を左へ伝えるときに使う右半分の積だけを残す。
    NTT<> ntt_;
    std::array<Polynomial, std::bit_width(kTridiagonalLimit) + 1> phases_;

    static Word Sum(Word a, Factor f, Word x, Word y)
    {
        return static_cast<Word>((a + std::uint64_t{f.d} * x + std::uint64_t{f.p} * y) % kTridiagonalPowerMod);
    }

    static void Trim(Polynomial &a)
    {
        while (!a.empty() && a.back() == 0)
        {
            a.pop_back();
        }
    }

    void Transform(Polynomial &a, std::size_t length)
    {
        if (!a.empty())
        {
            a.resize(length);
            ntt_.transform(a);
        }
    }

    // z^n=1 として変換した次数 n 以下の多項式を復元する。定数項が既知なので n 次の項も戻せる。
    void Unwrap(Polynomial &a, Word constant)
    {
        ntt_.transform(a, true);
        a.push_back(ConsecutiveSubtract(a.front(), constant));
        a.front() = constant;
        Trim(a);
    }

    const Polynomial &Phases(std::size_t length)
    {
        auto &z = phases_[std::countr_zero(length)];
        if (z.empty())
        {
            z.resize(length);
            z[1] = 1;
            ntt_.transform(z);
        }
        return z;
    }

    // 長さ n の変換値は長さ 2n での偶数番目に当たる。奇数番目は変数に原始 2n 乗根を掛けて求める。
    // 次数 n の項は定数項に加算済みなので、奇数番目の点ではその符号を反転する。
    Polynomial OddSamples(Polynomial a, Word constant, Coefficients z)
    {
        ntt_.transform(a, true);
        a.front() = ConsecutiveSubtract(2 * constant, a.front());
        for (std::size_t i = 1; i < a.size(); ++i)
        {
            a[i] = TridiagonalMultiply(a[i], z[i]);
        }
        ntt_.transform(a);
        return a;
    }

    // q は Q の長さ n の変換値。1/Q の k-n+1 次から k 次までの n 項も変換値で返す。
    Polynomial Half(Polynomial q, std::uint64_t k, Coefficients z)
    {
        const auto n = q.size(), h = n / 2;
        if (k < 2 * n)
        {
            Unwrap(q, 1);
            auto v = ConsecutiveReciprocalSlice(std::move(q), k - (n - 1), n, ntt_);
            ntt_.transform(v);
            return v;
        }

        auto odd = OddSamples(q, 1, z);
        Polynomial norm(n);
        // R(x²)=Q(x)Q(-x)。符号の異なる2点での評価値を組にする。
        for (std::size_t i = 0; i < h; ++i)
        {
            norm[2 * i] = TridiagonalMultiply(q[i], q[i + h]);
            norm[2 * i + 1] = TridiagonalMultiply(odd[i], odd[i + h]);
        }
        auto v = Half(std::move(norm), k / 2, z);
        // v の元の多項式を V とし、G(x)=x^s Q(-x)V(x²) を 2n 点で評価する。
        // s は k が偶数なら 1、奇数なら 0。G の n 次から 2n-1 次までを取り出す。
        const bool shift = (k & 1) == 0;
        for (std::size_t i = 0; i < h; ++i)
        {
            auto a = v[2 * i], b = v[2 * i + 1];
            if (shift)
            {
                a = TridiagonalMultiply(a, z[2 * i]);
                b = TridiagonalMultiply(b, z[2 * i + 1]);
            }
            const auto x = q[i], y = odd[i];
            q[i] = TridiagonalMultiply(q[i + h], a);
            odd[i] = TridiagonalMultiply(odd[i + h], b);
            q[i + h] = TridiagonalMultiply(x, shift ? ConsecutiveSubtract(0, a) : a);
            odd[i + h] = TridiagonalMultiply(y, shift ? ConsecutiveSubtract(0, b) : b);
        }
        // G の次数は 3n 未満。x^n=1 と x^n=-1 での余りの差は、中央の n 項の 2 倍になる。
        ntt_.transform(odd, true);
        for (std::size_t i = 1; i < n; ++i)
        {
            odd[i] = TridiagonalMultiply(odd[i], z[2 * n - i]);
        }
        ntt_.transform(odd);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto w = ConsecutiveSubtract(q[i], odd[i]);
            q[i] = (w + ((w & 1) ? kTridiagonalPowerMod : 0)) >> 1;
        }
        return q;
    }

    // 小さい行列では x^exponent を x^n Q(1/x) で割る。
    // 余りの x^(n-1) の係数を読みながら x を掛けると、1/Q の必要な n 項が順に得られる。
    static Polynomial Small(Polynomial q, std::uint64_t exponent, std::size_t n)
    {
        q.resize(n + 1);
        for (std::size_t i = 1; i <= n; ++i)
        {
            q[i] = ConsecutiveSubtract(0, q[i]);
        }
        std::array<Word, kTiny + 1> coef{};
        coef[1] = 1; // x^i の係数を coef[i+1] に置き、coef[0] は常に 0。
        for (auto bit = std::bit_floor(exponent); bit; bit >>= 1)
        {
            // 1係数に寄与する積は高々 2n 個。2*8*(mod-1)^2 は 64 ビットに収まる。
            std::array<std::uint64_t, 2 * kTiny> square{};
            const auto shift = (exponent & bit) != 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                for (std::size_t j = 0; j < n; ++j)
                {
                    square[i + j + shift] += std::uint64_t{coef[i + 1]} * coef[j + 1];
                }
            }
            for (auto i = 2 * n; i-- > n;)
            {
                const auto high = square[i] % kTridiagonalPowerMod;
                for (std::size_t j = 1; j <= n; ++j)
                {
                    square[i - j] += high * q[j];
                }
            }
            for (std::size_t i = 0; i < n; ++i)
            {
                coef[i + 1] = static_cast<Word>(square[i] % kTridiagonalPowerMod);
            }
        }
        Polynomial v(n);
        for (auto &x : v)
        {
            x = coef[n];
            for (auto j = n; j > 0; --j)
            {
                coef[j] = TridiagonalAdd(coef[j - 1], TridiagonalMultiply(x, q[n + 1 - j]));
            }
        }
        return v;
    }

    Polynomial Reciprocal(Polynomial q, std::uint64_t exponent)
    {
        const auto side = factors_.size(), n = std::bit_ceil(side);
        if (side <= kTiny)
        {
            return Small(std::move(q), exponent, side);
        }
        // 先頭に近い範囲や低次の分母には、途中で変換長を短くできる共通の処理を使う。
        if (exponent < 8 * n || q.size() <= n / 2 + 1)
        {
            return ConsecutiveReciprocalSlice(std::move(q), exponent - (side - 1), side, ntt_);
        }
        if (q.size() > n)
        {
            q.front() = TridiagonalAdd(q.front(), q.back());
        }
        q.resize(n);
        ntt_.transform(q);
        auto result = Half(std::move(q), exponent, Phases(2 * n));
        ntt_.transform(result, true);
        result.erase(result.begin(), result.begin() + (n - side));
        return result;
    }

    // 小区間では各行の遷移を直接掛ける。境界の p が 0 なら、
    // 左端で不要な第 2 行または右端で 0 になる第 2 列を空にする。
    Matrix Leaf(std::size_t first, std::size_t last) const
    {
        Matrix matrix;
        for (std::size_t j = 0; j < 2; ++j)
        {
            if (j && !factors_[last - 1].p)
            {
                break;
            }
            auto &a = matrix.terms[j], &b = matrix.terms[j + 2];
            a.resize(last - first + 1);
            b.resize(last - first + 1);
            a[0] = j == 0;
            b[0] = static_cast<Word>(j);
            for (auto i = last; i > first; --i)
            {
                for (auto k = last - i + 1; k > 0; --k)
                {
                    a[k] = Sum(a[k], factors_[i - 1], a[k - 1], b[k - 1]);
                    b[k] = a[k - 1];
                }
                b[0] = 0;
            }
            Trim(a);
            if (!first || !factors_[first - 1].p)
            {
                b.clear();
            }
            else
            {
                Trim(b);
            }
        }
        return matrix;
    }

    void Expand(Matrix &matrix, std::size_t n)
    {
        for (std::size_t j = 0; j < 4; ++j)
        {
            auto &a = matrix.terms[j];
            if (a.empty())
            {
                continue;
            }
            const auto h = a.size();
            if (matrix.transformed && 2 * h == n)
            {
                const auto odd = OddSamples(a, j == 0, Phases(n));
                a.resize(n);
                for (auto i = h; i-- > 0;)
                {
                    a[2 * i + 1] = odd[i];
                    a[2 * i] = a[i];
                }
            }
            else
            {
                if (matrix.transformed)
                {
                    Unwrap(a, j == 0);
                }
                Transform(a, n);
            }
        }
        matrix.transformed = true;
    }

    // a*b+c*d を求める。a または b が空なら、その行または列は丸ごと不要。
    // 残りの行と列では、共有する境界の p が 0 のときだけ第 2 項を省く。
    Polynomial Dot(Coefficients a, Coefficients b, Coefficients c, Coefficients d, bool transformed)
    {
        if (a.empty() || b.empty())
        {
            return {};
        }
        if (!transformed)
        {
            auto sum = ntt_.convolution_normalized({a.begin(), a.end()}, {b.begin(), b.end()});
            if (!c.empty())
            {
                auto right = ntt_.convolution_normalized({c.begin(), c.end()}, {d.begin(), d.end()});
                sum.resize(std::max(sum.size(), right.size()));
                for (std::size_t i = 0; i < right.size(); ++i)
                {
                    sum[i] = TridiagonalAdd(sum[i], right[i]);
                }
            }
            Trim(sum);
            return sum;
        }
        Polynomial x(a.size());
        if (c.empty())
        {
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                x[i] = TridiagonalMultiply(a[i], b[i]);
            }
        }
        else
        {
            for (std::size_t i = 0; i < x.size(); ++i)
            {
                x[i] = Sum(0, {a[i], c[i]}, b[i], d[i]);
            }
        }
        return x;
    }

    Matrix Build(std::size_t node, std::size_t first, std::size_t last)
    {
        if (last - first <= kBlock)
        {
            return Leaf(first, last);
        }
        const auto middle = first + (last - first) / 2;
        auto left = Build(2 * node + 1, first, middle);
        auto &right = right_[node];
        right = Build(2 * node + 2, middle, last);
        const auto &a = left.terms, &b = right.terms;
        if (left.transformed || right.transformed || 4 * std::max(a[0].size(), b[0].size()) >= last - first)
        {
            const auto n = std::bit_ceil(last - first);
            Expand(left, n);
            Expand(right, n);
        }
        Matrix result;
        result.transformed = right.transformed;
        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto row = i & 2, col = i & 1;
            result.terms[i] = Dot(a[row], b[col], a[row + 1], b[col + 2], result.transformed);
        }
        return result;
    }

    // [first,last) では Q_last/Q_0 と z Q_{last+1}/Q_0 の
    // exponent-last+1 次から exponent-first 次までがあればよい。
    void WriteRange(std::size_t node, std::size_t first, std::size_t last, Coefficients tail, Coefficients next, Column output)
    {
        const auto size = last - first;
        if (size <= kBlock)
        {
            std::array<Word, kBlock> a{}, b{};
            std::copy(tail.begin(), tail.end(), a.begin());
            std::copy(next.begin(), next.end(), b.begin());
            for (auto i = last; i > first; --i)
            {
                output[i - 1] = TridiagonalMultiply(output[i - 1], a[0]);
                for (std::size_t k = 0; k < i - first - 1; ++k)
                {
                    const auto x = a[k];
                    a[k] = Sum(a[k + 1], factors_[i - 1], x, b[k]);
                    b[k] = x;
                }
            }
            return;
        }
        const auto middle = first + size / 2, offset = last - middle;
        WriteRange(2 * node + 2, middle, last, tail.first(offset), next.empty() ? next : next.first(offset), output);

        // 右の行列を掛け、左で使う高位の係数を切り出す。低位への回り込みは影響しない。
        const auto &matrix = right_[node];
        const auto &m = matrix.terms;
        Polynomial a, b;
        if (matrix.transformed)
        {
            a.assign(tail.begin(), tail.end());
            b.assign(next.begin(), next.end());
            Transform(a, m[0].size());
            Transform(b, m[0].size());
            tail = a;
            next = b;
        }
        auto left = Dot(m[0], tail, m[1], next, matrix.transformed);
        auto other = Dot(m[2], tail, m[3], next, matrix.transformed);
        if (matrix.transformed)
        {
            ntt_.transform(left, true);
            ntt_.transform(other, true);
        }
        left.resize(size);
        Coefficients second;
        if (!m[2].empty())
        {
            other.resize(size);
            second = Coefficients(other).subspan(offset);
        }
        WriteRange(2 * node + 1, first, middle, Coefficients(left).subspan(offset), second, output);
    }

    static Word Power(Word x, std::uint64_t k)
    {
        Word value = 1;
        for (; k; k >>= 1)
        {
            if (k & 1)
            {
                value = TridiagonalMultiply(value, x);
            }
            x = TridiagonalMultiply(x, x);
        }
        return value;
    }

    // T=dI+L では経路の重みに二項係数と d のべきを掛ける。
    static void Shift(std::uint64_t exponent, Word diagonal, Column output)
    {
        const auto n = output.size();
        if (!diagonal)
        {
            const auto x = output.back();
            std::fill(output.begin(), output.end(), 0);
            if (exponent == n - 1)
            {
                output.back() = x;
            }
            return;
        }
        Word falling = 1, factorial = 1;
        for (std::size_t i = 1; i < n; ++i)
        {
            falling = TridiagonalMultiply(falling, static_cast<Word>((exponent - (i - 1)) % kTridiagonalPowerMod));
            factorial = TridiagonalMultiply(factorial, static_cast<Word>(i));
            output[i] = TridiagonalMultiply(output[i], falling);
        }
        auto scale = TridiagonalMultiply(Power(factorial, kTridiagonalPowerMod - 2), Power(diagonal, exponent - (n - 1)));
        for (auto i = n; i-- > 0;)
        {
            output[i] = TridiagonalMultiply(output[i], scale);
            scale = TridiagonalMultiply(scale, TridiagonalMultiply(diagonal, static_cast<Word>(i)));
        }
    }

    void Evaluate(std::uint64_t exponent, Column output)
    {
        const auto side = factors_.size();
        right_.resize(std::bit_ceil(side) / kBlock);
        auto root = Build(0, 0, side);
        auto &q = root.terms[0];
        if (root.transformed)
        {
            Unwrap(q, 1);
        }
        auto reciprocal = Reciprocal(std::move(q), exponent);
        WriteRange(0, 0, side, reciprocal, {}, output);
    }

public:
    TridiagonalContinuants(std::span<const std::int64_t> diagonal, std::span<const std::int64_t> lower,
                           std::span<const std::int64_t> upper)
        : factors_(diagonal.size())
    {
        for (std::size_t i = 0; i < diagonal.size(); ++i)
        {
            factors_[i].d = ConsecutiveSubtract(0, TridiagonalResidue(diagonal[i]));
            if (i < upper.size())
            {
                factors_[i].p = ConsecutiveSubtract(0, TridiagonalMultiply(TridiagonalResidue(lower[i]), TridiagonalResidue(upper[i])));
            }
        }
    }

    void WriteColumn(std::uint64_t exponent, Column output)
    {
        const auto n = output.size();
        const auto diagonal = factors_.front().d;
        if (std::all_of(factors_.begin(), factors_.end(), [&](Factor f)
                        {
                            return !f.p && f.d == diagonal;
                        }))
        {
            Shift(exponent, ConsecutiveSubtract(0, diagonal), output);
            return;
        }
        if (!std::all_of(factors_.begin(), factors_.end(), [](Factor f)
                         {
                             return f.d == 0;
                         }))
        {
            Evaluate(exponent, output);
            return;
        }

        // 主対角がすべて 0 なら、2歩ごとの偶数行に絞る。奇数乗なら最後の1歩を足す。
        auto original = std::move(factors_);
        factors_.resize((n + 1) / 2);
        for (std::size_t j = 0; j < factors_.size(); ++j)
        {
            const auto left = j ? original[2 * j - 1].p : 0;
            const auto right = original[2 * j].p;
            factors_[j].d = TridiagonalAdd(left, right);
            factors_[j].p = j + 1 < factors_.size() ? ConsecutiveSubtract(0, TridiagonalMultiply(right, original[2 * j + 1].p)) : 0;
        }
        Polynomial even(factors_.size(), 1);
        Evaluate(exponent / 2, even);
        for (std::size_t i = 0; i < n; ++i)
        {
            if ((i ^ exponent) & 1)
            {
                output[i] = 0;
            }
            else
            {
                auto weight = even[i / 2];
                if ((i & 1) && i + 1 < n)
                {
                    weight = ConsecutiveSubtract(weight, TridiagonalMultiply(original[i].p, even[i / 2 + 1]));
                }
                output[i] = TridiagonalMultiply(output[i], weight);
            }
        }
    }
};
} // namespace detail

[[nodiscard]] inline std::vector<std::uint32_t> tridiagonal_power_first_column(
    std::uint64_t exponent, std::span<const std::int64_t> lower, std::span<const std::int64_t> diagonal,
    std::span<const std::int64_t> upper)
{
    const auto side = diagonal.size();
    const auto off_diagonal = side == 0 ? 0 : side - 1;
    if (lower.size() != off_diagonal || upper.size() != off_diagonal)
    {
        throw std::invalid_argument("tridiagonal_power_first_column: diagonal sizes differ");
    }
    if (side == 0)
    {
        return {};
    }
    auto active = exponent < side ? static_cast<std::size_t>(exponent) + 1 : side;
    if (active > detail::kTridiagonalLimit)
    {
        throw std::length_error("tridiagonal_power_first_column: too many active rows");
    }
    std::vector<std::uint32_t> result(side);
    result[0] = 1;
    if (exponent == 0)
    {
        return result;
    }
    // 下対角を 1 にそろえる。各行の倍率を出力先に置き、最後にその行の係数を掛ける。
    for (std::size_t i = 1; i < active; ++i)
    {
        const auto edge = detail::TridiagonalResidue(lower[i - 1]);
        if (edge == 0)
        {
            active = i; // 第 0 行からここを越えて先へ進めない。
            break;
        }
        result[i] = detail::TridiagonalMultiply(result[i - 1], edge);
    }
    detail::TridiagonalContinuants system(diagonal.first(active), lower.first(active - 1), upper.first(active - 1));
    system.WriteColumn(exponent, std::span(result).first(active));
    return result;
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


#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace
{
constexpr std::uint32_t kMod = 998244353;

std::uint32_t Product(std::uint32_t a, std::uint32_t b)
{
    return static_cast<std::uint32_t>(std::uint64_t{a} * b % kMod);
}

std::uint32_t Power(std::uint32_t base, std::uint32_t exponent)
{
    std::uint32_t result = 1;
    for (; exponent != 0; exponent >>= 1)
    {
        if ((exponent & 1u) != 0)
        {
            result = Product(result, base);
        }
        base = Product(base, base);
    }
    return result;
}
} // namespace

int main()
{
    std::uint64_t n{}, width{};
    verify_in >> n >> width;
    const auto m = static_cast<std::size_t>(std::min(n, width));
    std::vector<std::int64_t> diagonal(m + 1), lower(m), upper(m);
    for (std::size_t i = 0; i < m; ++i)
    {
        const auto remaining = static_cast<std::int64_t>(m - i);
        const auto chosen = static_cast<std::int64_t>(i);
        lower[i] = remaining * (remaining + 1);
        upper[i] = i == 0 ? 1 : (chosen + 1) * (chosen + 1);
        diagonal[i + 1] = 2 * (chosen + 1) * remaining;
    }
    const auto current = sirkit::tridiagonal_power_first_column(n - m, lower, diagonal, upper);

    std::vector<std::uint32_t> factorial(m + 1, 1), inverse_factorial(m + 1);
    for (std::size_t i = 2; i <= m; ++i)
    {
        factorial[i] = Product(factorial[i - 1], static_cast<std::uint32_t>(i));
    }
    inverse_factorial[m] = Power(factorial[m], kMod - 2);
    for (auto i = m; i != 0; --i)
    {
        inverse_factorial[i - 1] = Product(inverse_factorial[i], static_cast<std::uint32_t>(i));
    }
    std::vector<std::uint32_t> first(m + 1);
    for (std::size_t i = 0; i <= m; ++i)
    {
        const auto value = Product(factorial[m - i], inverse_factorial[i]);
        first[i] = (i & 1u) == 0 ? value : kMod - value;
    }
    sirkit::NTT<> convolution;
    const auto tail = convolution.convolution_normalized(std::move(first), std::move(inverse_factorial));
    std::uint32_t total = 0;
    for (std::size_t j = 0; j <= m; ++j)
    {
        total += Product(Product(current[j], factorial[m - j]), tail[m - j]);
        if (total >= kMod)
        {
            total -= kMod;
        }
    }
    verify_out << Product(total, factorial[m]) << '\n';
}
