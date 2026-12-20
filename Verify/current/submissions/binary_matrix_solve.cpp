#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 32e0efb29963edefe3fe4c424a4deeb5f63914dc3d8ffe103632ed74fbe011fc
// Verify: https://judge.yosupo.jp/problem/system_of_linear_equations_mod_2
// Submission: https://judge.yosupo.jp/submission/424350

// Library: Math/Binary_Matrix.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考: https://nyaannyaan.github.io/library/matrix/f2-matrix.hpp
// GF(2)の掃き出し法・機能選定を参考に独立実装。内部bit kernelはDynamicBitsetと同一guardで共有。
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/binary_matrix.md
// API一覧
// BinaryMatrix(rows=0,cols=0): 全0行列。O(rows*ceil(cols/64))時間/領域。GF(2)上の要素0/1を扱う。
// rows()/cols()/empty(): 行数/列数/要素が0個か。row_words(row): 列0を最下位bitとするconst word span。
// test(row,col)/operator()(row,col): bool取得。set(row,col,value=true)/flip(row,col): 要素変更、*thisを返す。
// set_row(row,bits): 列数と同じ長さの0/1文字列で1行を上書きする。先頭が列0。*thisを返す。O(1+cols)。
// row_string(row): 列0から順に1行を0と1の文字列にして返す。O(1+cols)。
// swap_rows(a,b), xor_rows(target,source,first_col=0): 行交換/first_col以降だけの行XOR。自己XOR可。
// transpose(): 転置。multiply(other)/operator*: 積。operator*=は自己参照可。pow(uint64_t): 正方行列の累乗。
// identity(n): 単位行列。+= / + / ^= / ^は同形行列のGF(2)和。==は形と全要素の一致。
// rank(): 階数。determinant(): 正方行列の行列式bool。0x0の行列式は1。
// rank_from_rows(rows,cols,next_row): next_row()から0/1文字列を順に受け取って階数を返す。空なら呼ばない。
// 非空なら全行を取得。64列以下はO(1+rows*cols)時間・O(1)領域。
// 65列以上は全行を読み、rankと同じ時間・O(1+rows*ceil(cols/64))領域。行の取得時間を除く。
// inverse(): optional<BinaryMatrix>、非正則ならnullopt。0x0は0x0単位行列を返す。
// solve(span<const uint8_t> rhs): Ax=rhsのoptional<LinearSolution>、不能ならnullopt。rhsは行数個の0/1。
// LinearSolution {particular,kernel,pivot_columns}: particularは列数個のuint8_t特解、
//   kernelは各行が核の基底となる(列数-rank)x列数の行列。任意解は特解と基底行の線形結合。
//   pivot_columnsはRREFのpivot列。0行/0列も可。0行では全変数が自由、0列ではrhsが全0の場合のみ可。
// reset(rows=0,cols=0)/clear(): 再初期化/0x0。copyは独立所有・代入強保証、move元は0x0で再利用可。
// swapはO(1)。set/test/flip/形照会はO(1)、行操作はO(ceil(cols/64))、転置O(rows*cols)。
// R×MとM×Kの積はK>=16ならO(1+R*(1+M)*ceil(K/64))時間。作業表は通常最大32 KiB。AVX2では最大1 MiBの表または64 KiBの表とO(R+ceil(K/64))語。
// K<16では転置と内積を使い、O(1+M*K+R*ceil(K/64)+R*K*ceil(M/64))時間。
// 累乗は行列積O(log(k+1))回。内側0次元でも結果の全0領域は確保する。
// rank/determinant/inverseの消去は最悪O(1+rows*cols + rows*min(rows,cols)*ceil(cols/64))時間。元行列を変更しない。
// solveは上記にO(rows+cols+cols*(cols-rank))時間を追加、核は(cols-rank)*ceil(cols/64)語。
// LinearSolutionも独立copy/代入強保証、move元の全フィールドは空。swapはO(1)。
// 確保失敗時は元の内容/viewを維持。viewは成功したreset/clear/代入/所有権移動まで有効。
// 番号・形・set_rowの長さと文字・rhs長/参照したrhsの0/1検査はSKIP_RUNTIME_CHECKSで除外。容量保護・数学的0判定は維持。
// 0列のsolveは非0のrhsを見つけた時点で終了し、それ以降のrhsは検査しない。
// SIRKIT_DISABLE_SIMDはset_row・row_string・行列式・行列積・共有bit kernelの追加CPU判定と専用実装を除く。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <immintrin.h>
#endif
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__aarch64__) || defined(_M_ARM64)) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DYNAMIC_BITSET_WORD_OPERATIONS_DEFINED
#define SIRKIT_DYNAMIC_BITSET_WORD_OPERATIONS_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline constexpr std::size_t kBitsetVectorMinWords = 64;

inline unsigned bitset_word_popcount(std::uint64_t x) noexcept {
    x -= (x >> 1) & UINT64_C(0x5555555555555555);
    x = (x & UINT64_C(0x3333333333333333)) + ((x >> 2) & UINT64_C(0x3333333333333333));
    x = (x + (x >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
    return static_cast<unsigned>((x * UINT64_C(0x0101010101010101)) >> 56);
}
inline std::size_t bitset_count_words_scalar(const std::uint64_t* words, std::size_t count) noexcept {
    std::size_t result = 0;
    for (std::size_t i = 0; i < count; ++i) result += bitset_word_popcount(words[i]);
    return result;
}
inline std::size_t bitset_intersection_words_scalar(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    std::size_t result = 0;
    for (std::size_t i = 0; i < count; ++i) result += bitset_word_popcount(a[i] & b[i]);
    return result;
}
inline bool bitset_intersection_parity_words_scalar(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < count; ++i) value ^= a[i] & b[i];
    return (bitset_word_popcount(value) & 1) != 0;
}

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))

__attribute__((target("popcnt"))) inline std::size_t bitset_count_words_popcnt(const std::uint64_t* a,std::size_t n) noexcept {
    std::size_t s0=0,s1=0,s2=0,s3=0,i=0;
    for(;n-i>=4;i+=4){s0+=static_cast<unsigned>(__builtin_popcountll(a[i]));s1+=static_cast<unsigned>(__builtin_popcountll(a[i+1]));s2+=static_cast<unsigned>(__builtin_popcountll(a[i+2]));s3+=static_cast<unsigned>(__builtin_popcountll(a[i+3]));}
    for(;i<n;++i)s0+=static_cast<unsigned>(__builtin_popcountll(a[i]));
    return s0+s1+s2+s3;
}
__attribute__((target("popcnt"))) inline std::size_t bitset_intersection_words_popcnt(const std::uint64_t* a,const std::uint64_t* b,std::size_t n) noexcept {
    std::size_t s0=0,s1=0,s2=0,s3=0,i=0;
    for(;n-i>=4;i+=4){s0+=static_cast<unsigned>(__builtin_popcountll(a[i]&b[i]));s1+=static_cast<unsigned>(__builtin_popcountll(a[i+1]&b[i+1]));s2+=static_cast<unsigned>(__builtin_popcountll(a[i+2]&b[i+2]));s3+=static_cast<unsigned>(__builtin_popcountll(a[i+3]&b[i+3]));}
    for(;i<n;++i)s0+=static_cast<unsigned>(__builtin_popcountll(a[i]&b[i]));
    return s0+s1+s2+s3;
}
__attribute__((target("avx2,popcnt"))) inline std::size_t bitset_count_words_avx2(const std::uint64_t* a,std::size_t n) noexcept {
    const auto table=_mm256_setr_epi8(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4);
    const auto mask=_mm256_set1_epi8(15),zero=_mm256_setzero_si256();auto total=zero;std::size_t i=0;
    for(;n-i>=4;i+=4){const auto x=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a+i));const auto lo=_mm256_shuffle_epi8(table,_mm256_and_si256(x,mask));const auto hi=_mm256_shuffle_epi8(table,_mm256_and_si256(_mm256_srli_epi16(x,4),mask));total=_mm256_add_epi64(total,_mm256_sad_epu8(_mm256_add_epi8(lo,hi),zero));}
    alignas(32) std::uint64_t lanes[4];_mm256_store_si256(reinterpret_cast<__m256i*>(lanes),total);auto result=lanes[0]+lanes[1]+lanes[2]+lanes[3];
    for(;i<n;++i)result+=static_cast<unsigned>(__builtin_popcountll(a[i]));
    return static_cast<std::size_t>(result);
}
__attribute__((target("avx2,popcnt"))) inline std::size_t bitset_intersection_words_avx2(const std::uint64_t* a,const std::uint64_t* b,std::size_t n) noexcept {
    const auto table=_mm256_setr_epi8(0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4,0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4);
    const auto mask=_mm256_set1_epi8(15),zero=_mm256_setzero_si256();auto total=zero;std::size_t i=0;
    for(;n-i>=4;i+=4){const auto x=_mm256_and_si256(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a+i)),_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b+i)));const auto lo=_mm256_shuffle_epi8(table,_mm256_and_si256(x,mask));const auto hi=_mm256_shuffle_epi8(table,_mm256_and_si256(_mm256_srli_epi16(x,4),mask));total=_mm256_add_epi64(total,_mm256_sad_epu8(_mm256_add_epi8(lo,hi),zero));}
    alignas(32) std::uint64_t lanes[4];_mm256_store_si256(reinterpret_cast<__m256i*>(lanes),total);auto result=lanes[0]+lanes[1]+lanes[2]+lanes[3];
    for(;i<n;++i)result+=static_cast<unsigned>(__builtin_popcountll(a[i]&b[i]));
    return static_cast<std::size_t>(result);
}

__attribute__((target("avx2,popcnt"), noinline)) inline std::size_t bitset_parity_words_avx2(const std::uint64_t* a,const std::uint64_t* b,std::size_t n)noexcept {
    auto total=_mm256_setzero_si256();std::size_t i=0;
    for(;n-i>=4;i+=4)total=_mm256_xor_si256(total,_mm256_and_si256(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(a+i)),_mm256_loadu_si256(reinterpret_cast<const __m256i*>(b+i))));
    alignas(32)std::uint64_t lanes[4];_mm256_store_si256(reinterpret_cast<__m256i*>(lanes),total);auto value=lanes[0]^lanes[1]^lanes[2]^lanes[3];
    for(;i<n;++i)value^=a[i]&b[i];
    return static_cast<unsigned>(__builtin_popcountll(value))&1;
}

inline unsigned bitset_cpu_features() noexcept {
    static const unsigned features = (__builtin_cpu_supports("popcnt") ? 1U : 0U) | (__builtin_cpu_supports("avx2") ? 2U : 0U);
    return features;
}
#endif

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && (defined(__AVX512F__) || defined(SIRKIT_ENABLE_AVX512))
template <bool Intersection>
[[gnu::target("avx512f,avx512vpopcntdq,popcnt")]]
inline std::size_t bitset_count_words_avx512(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    auto total = _mm512_setzero_si512();
    std::size_t i = 0;
    for (; count - i >= 8; i += 8) {
        auto value = _mm512_loadu_si512(a + i);
        if constexpr (Intersection) value = _mm512_and_si512(value, _mm512_loadu_si512(b + i));
        total = _mm512_add_epi64(total, _mm512_maskz_popcnt_epi64(0xff, value));
    }
    auto result = static_cast<std::size_t>(_mm512_reduce_add_epi64(total));
    for (; i < count; ++i) {
        auto value = a[i];
        if constexpr (Intersection) value &= b[i];
        result += static_cast<unsigned>(__builtin_popcountll(value));
    }
    return result;
}

[[gnu::target("avx512f")]]
inline bool bitset_parity_words_avx512(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    auto total = _mm512_setzero_si512();
    std::size_t i = 0;
    for (; count - i >= 8; i += 8) {
        total = _mm512_xor_si512(total, _mm512_and_si512(_mm512_loadu_si512(a + i), _mm512_loadu_si512(b + i)));
    }
    std::uint64_t lanes[8];
    _mm512_storeu_si512(lanes, total);
    std::uint64_t result = 0;
    for (const auto lane : lanes) result ^= lane;
    for (; i < count; ++i) result ^= a[i] & b[i];
    return (bitset_word_popcount(result) & 1) != 0;
}
#endif

#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__aarch64__) || defined(_M_ARM64)) && defined(__ARM_NEON)
template <bool Intersection>
inline uint8x16_t bitset_count_two_words_neon(const std::uint64_t* a, const std::uint64_t* b,
                                             std::size_t offset) noexcept {
    auto value = vld1q_u64(a + offset);
    if constexpr (Intersection) value = vandq_u64(value, vld1q_u64(b + offset));
    return vcntq_u8(vreinterpretq_u8_u64(value));
}

template <bool Intersection>
inline std::size_t bitset_count_words_neon(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    auto total = vdupq_n_u64(0);
    std::size_t i = 0;
    for (; count - i >= 8; i += 8) {
        const auto left = vaddq_u8(bitset_count_two_words_neon<Intersection>(a, b, i),
                                  bitset_count_two_words_neon<Intersection>(a, b, i + 2));
        const auto right = vaddq_u8(bitset_count_two_words_neon<Intersection>(a, b, i + 4),
                                   bitset_count_two_words_neon<Intersection>(a, b, i + 6));
        const auto counts = vaddq_u8(left, right);
        total = vpadalq_u32(total, vpaddlq_u16(vpaddlq_u8(counts)));
    }
    auto result = static_cast<std::size_t>(vaddvq_u64(total));
    for (; i < count; ++i) {
        auto value = a[i];
        if constexpr (Intersection) value &= b[i];
        result += bitset_word_popcount(value);
    }
    return result;
}

inline bool bitset_parity_words_neon(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    auto total = vdupq_n_u64(0);
    std::size_t i = 0;
    for (; count - i >= 2; i += 2) total = veorq_u64(total, vandq_u64(vld1q_u64(a + i), vld1q_u64(b + i)));
    auto result = vgetq_lane_u64(total, 0) ^ vgetq_lane_u64(total, 1);
    for (; i < count; ++i) result ^= a[i] & b[i];
    return (bitset_word_popcount(result) & 1) != 0;
}
#endif

inline std::size_t bitset_count_words_fallback(const std::uint64_t* words, std::size_t count) noexcept {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#if !(defined(__clang__) && defined(__AVX2__))
    if (count >= 4) {
        const auto features = bitset_cpu_features();
        if (count >= 64 && features == 3) return bitset_count_words_avx2(words, count);
        if (features & 1) return bitset_count_words_popcnt(words, count);
    }
#endif
#endif
    return bitset_count_words_scalar(words, count);
}
inline std::size_t bitset_intersection_words_fallback(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#if !(defined(__clang__) && defined(__AVX2__))
    if (count >= 4) {
        const auto features = bitset_cpu_features();
        if (count >= 64 && features == 3) return bitset_intersection_words_avx2(a, b, count);
        if (features & 1) return bitset_intersection_words_popcnt(a, b, count);
    }
#endif
#endif
    return bitset_intersection_words_scalar(a, b, count);
}
inline bool bitset_intersection_parity_words_fallback(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
#if !defined(SIRKIT_DISABLE_SIMD) && (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#if !(defined(__clang__) && defined(__AVX2__))
    if (count >= 64 && bitset_cpu_features() == 3) return bitset_parity_words_avx2(a, b, count) != 0;
#endif
#endif
    return bitset_intersection_parity_words_scalar(a, b, count);
}

template <bool Intersection, bool Parity>
inline std::size_t bitset_reduce_words_fallback(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    if constexpr (Parity) return bitset_intersection_parity_words_fallback(a, b, count);
    else if constexpr (Intersection) return bitset_intersection_words_fallback(a, b, count);
    else return bitset_count_words_fallback(a, count);
}

#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__)) && (defined(__AVX512F__) || defined(SIRKIT_ENABLE_AVX512))
template <bool Intersection, bool Parity = false>
inline std::size_t bitset_reduce_words(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    if (count >= kBitsetVectorMinWords && __builtin_cpu_supports("avx512f")) {
        if constexpr (Parity) {
            return bitset_parity_words_avx512(a, b, count);
        } else if (__builtin_cpu_supports("avx512vpopcntdq") && __builtin_cpu_supports("popcnt")) {
            return bitset_count_words_avx512<Intersection>(a, b, count);
        }
    }
    return bitset_reduce_words_fallback<Intersection, Parity>(a, b, count);
}
#elif !defined(SIRKIT_DISABLE_SIMD) && (defined(__aarch64__) || defined(_M_ARM64)) && defined(__ARM_NEON)
template <bool Intersection, bool Parity = false>
inline std::size_t bitset_reduce_words(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    if (count >= kBitsetVectorMinWords) {
        if constexpr (Parity) return bitset_parity_words_neon(a, b, count);
        else return bitset_count_words_neon<Intersection>(a, b, count);
    }
    return bitset_reduce_words_fallback<Intersection, Parity>(a, b, count);
}
#else
template <bool Intersection, bool Parity = false>
inline std::size_t bitset_reduce_words(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    return bitset_reduce_words_fallback<Intersection, Parity>(a, b, count);
}
#endif

inline std::size_t bitset_count_words(const std::uint64_t* words, std::size_t count) noexcept {
    return bitset_reduce_words<false>(words, nullptr, count);
}
inline std::size_t bitset_intersection_words(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    return bitset_reduce_words<true>(a, b, count);
}
inline bool bitset_intersection_parity_words(const std::uint64_t* a, const std::uint64_t* b, std::size_t count) noexcept {
    return bitset_reduce_words<true, true>(a, b, count) != 0;
}
}
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstring>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <memory>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <optional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

#ifndef SIRKIT_BINARY_MATRIX_DEFINED
#define SIRKIT_BINARY_MATRIX_DEFINED
class BinaryMatrix {
public:
    struct LinearSolution;
private:
    std::size_t rows_ = 0, cols_ = 0, stride_ = 0;
    std::vector<std::uint64_t> data_;
    static std::size_t stride_for(std::size_t cols) noexcept { return cols / 64 + (cols % 64 != 0); }
    static std::size_t storage_size(std::size_t rows, std::size_t stride) {
        const auto limit = std::vector<std::uint64_t>().max_size();
        if (stride && rows > limit / stride) throw std::length_error("BinaryMatrix capacity");
        return rows * stride;
    }
    void check_row(std::size_t row) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (row >= rows_) throw std::out_of_range("BinaryMatrix row");
#else
        (void)row;
#endif
    }
    void check_position(std::size_t row, std::size_t col) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (row >= rows_ || col >= cols_) throw std::out_of_range("BinaryMatrix position");
#else
        (void)row; (void)col;
#endif
    }
    void check_same_shape(const BinaryMatrix& other) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (rows_ != other.rows_ || cols_ != other.cols_) throw std::invalid_argument("BinaryMatrix shape");
#else
        (void)other;
#endif
    }
    // 0と1が最下位ビットだけで異なる環境では各バイトの上位7ビットを一括で検査する。
    void check_bits([[maybe_unused]] std::string_view bits) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (bits.size() != cols_) throw std::invalid_argument("BinaryMatrix row length");
        std::size_t i = 0;
#if '0' % 2 == 0
        constexpr auto zeros = UINT64_C(0x0101010101010101) * '0';
        for (; cols_ - i >= 8; i += 8) {
            std::uint64_t chunk;
            std::memcpy(&chunk, bits.data() + i, sizeof(chunk));
            if ((chunk ^ zeros) & UINT64_C(0xfefefefefefefefe))
                throw std::invalid_argument("BinaryMatrix row bit");
        }
#endif
        for (; i < cols_; ++i)
            if (bits[i] != '0' && bits[i] != '1') throw std::invalid_argument("BinaryMatrix row bit");
#endif
    }
    void check_square() const {
#ifndef SKIP_RUNTIME_CHECKS
        if (rows_ != cols_) throw std::invalid_argument("BinaryMatrix square");
#endif
    }
    void xor_suffix(std::size_t target, std::size_t source, std::size_t first_word) noexcept {
        const auto t = target * stride_, s = source * stride_;
        for (std::size_t word = first_word; word < stride_; ++word) data_[t + word] ^= data_[s + word];
    }
    // 右行列の Bits 行の部分集合ごとに XOR を作る。各表の先頭は空集合で常に0。
    template <std::size_t Bits>
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    [[gnu::always_inline]]
#endif
    void multiply_blocks(const BinaryMatrix &other, BinaryMatrix &result, std::size_t begin, std::size_t inner) const
    {
        constexpr std::size_t tile = 64, entries = std::size_t{1} << Bits;
        constexpr std::size_t groups = Bits == 8 ? 8 : 4;
        const auto width = other.stride_;
        const auto pitch = entries * std::min(width, tile);
        std::vector<std::uint64_t> table(groups * pitch);
        for (std::size_t col = 0; col < width; col += tile)
        {
            const auto words = std::min(tile, width - col);
            for (std::size_t first = begin; first < inner; first += groups * Bits)
            {
                for (std::size_t bit = 0; bit < groups * Bits; ++bit)
                {
                    const auto *source = other.data_.data() + (first + bit) * width + col;
                    auto *group = table.data() + (bit / Bits) * pitch;
                    const auto offset = (std::size_t{1} << (bit % Bits)) * words;
                    for (std::size_t i = 0; i < offset; i += words)
                        for (std::size_t j = 0; j < words; ++j)
                            group[offset + i + j] = group[i + j] ^ source[j];
                }
                for (std::size_t row = 0; row < rows_; ++row)
                {
                    auto mask = data_[row * stride_ + first / 64] >> (first % 64);
                    const std::uint64_t *selected[groups];
                    for (std::size_t g = 0; g < groups; ++g)
                    {
                        selected[g] = table.data() + g * pitch + (mask & (entries - 1)) * words;
                        mask >>= Bits;
                    }
                    auto *out = result.data_.data() + row * width + col;
                    for (std::size_t j = 0; j < words; ++j)
                    {
                        auto value = selected[0][j] ^ selected[1][j] ^ selected[2][j] ^ selected[3][j];
                        if constexpr (groups == 8)
                            value ^= selected[4][j] ^ selected[5][j] ^ selected[6][j] ^ selected[7][j];
                        out[j] ^= value;
                    }
                }
            }
        }
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    // 左の各行で少ない側を数える。合計が多ければ結果を書き始める前に表方式に戻る。
    [[gnu::target("avx2")]]
    bool multiply_by_exceptions(const BinaryMatrix& other, BinaryMatrix& result, std::size_t inner) const {
        const auto blocks = inner / 64, width = other.stride_;
        auto budget = rows_ * blocks / 4;
        std::vector<unsigned char> complement(rows_);
        for (std::size_t i = 0; i < rows_; ++i) {
            std::size_t ones = 0;
            for (std::size_t k = 0; k < blocks; ++k)
                ones += std::popcount(data_[i * stride_ + k]);
            const auto smaller = std::min(ones, inner - ones);
            if (smaller > budget) return false;
            budget -= smaller;
            complement[i] = ones > inner / 2;
        }
        // 1が多い行では、右の全行の和から0の位置の行をもう一度 XOR して消す。
        std::vector<std::uint64_t> total(width);
        for (std::size_t k = 0; k < inner; ++k)
            xor_words(total.data(), width, total.data(), other.data_.data() + k * width);
        for (std::size_t i = 0; i < rows_; ++i) {
            auto* out = result.data_.data() + i * width;
            if (complement[i]) std::copy_n(total.data(), width, out);
            for (std::size_t k = 0; k < blocks; ++k) {
                auto bits = data_[i * stride_ + k];
                bits ^= std::uint64_t{0} - complement[i];
                while (bits) {
                    const auto row = k * 64 + std::countr_zero(bits);
                    xor_words(out, width, out, other.data_.data() + row * width);
                    bits &= bits - 1;
                }
            }
        }
        return true;
    }
    // 左行列から同じ位置の64ビットを連続して読めるようにする。
    // 出力は256列ずつ集計し、右行列の8組の表を合わせて64 KiBに収める。
    [[gnu::target("avx2")]]
    void multiply_panels(const BinaryMatrix& other, BinaryMatrix& result, std::size_t inner) const {
        if (multiply_by_exceptions(other, result, inner)) return;
        constexpr std::size_t words = 4, batch = 64;
        struct alignas(32) Strip { std::uint64_t data[words]; };
        const auto width = other.stride_, blocks = inner / 64;
        // 隣の組の書き込みが同じキャッシュセットに集中しないように64バイトの隙間を空ける。
        const auto pitch = rows_ + 8;
        auto keys = std::make_unique_for_overwrite<std::uint64_t[]>(pitch * std::min(blocks, batch));
        std::vector<Strip> table(8 * 256), sums(rows_);
        for (std::size_t first = 0; first < blocks; first += batch) {
            const auto count = std::min(blocks - first, batch);
            for (std::size_t row = 0; row < rows_; ++row)
                for (std::size_t k = 0; k < count; ++k)
                    keys[k * pitch + row] = data_[row * stride_ + first + k];
            for (std::size_t col = 0; col < width; col += words) {
                const auto bytes = std::min(width - col, words) * sizeof(std::uint64_t);
                for (std::size_t k = 0; k < count; ++k) {
                    for (std::size_t g = 0; g < 8; ++g) {
                        auto* part = table.data() + g * 256;
                        for (unsigned b = 0; b < 8; ++b) {
                            const auto row = (first + k) * 64 + g * 8 + b;
                            Strip src{};
                            const auto* ptr = other.data_.data() + row * width + col;
                            if (bytes == sizeof(Strip)) std::memcpy(src.data, ptr, sizeof(Strip));
                            else std::memcpy(src.data, ptr, bytes);
                            const unsigned offset = 1u << b;
                            for (unsigned i = 0; i < offset; ++i)
                                for (std::size_t j = 0; j < words; ++j)
                                    part[offset + i].data[j] = part[i].data[j] ^ src.data[j];
                        }
                    }
                    for (std::size_t row = 0; row < rows_; ++row) {
                        const auto* p = reinterpret_cast<const unsigned char*>(&keys[k * pitch + row]);
                        for (std::size_t j = 0; j < words; ++j)
                            sums[row].data[j] ^= table[p[0]].data[j] ^ table[256 + p[1]].data[j]
                                ^ table[512 + p[2]].data[j] ^ table[768 + p[3]].data[j]
                                ^ table[1024 + p[4]].data[j] ^ table[1280 + p[5]].data[j]
                                ^ table[1536 + p[6]].data[j] ^ table[1792 + p[7]].data[j];
                    }
                }
                for (std::size_t row = 0; row < rows_; ++row) {
                    auto* out = result.data_.data() + row * width + col;
                    if (!first) std::memcpy(out, sums[row].data, bytes);
                    else xor_words(out, bytes / sizeof(std::uint64_t), out, sums[row].data);
                    sums[row] = {};
                }
            }
        }
    }
    [[gnu::target("avx2")]]
    void multiply_narrow(const BinaryMatrix& other, BinaryMatrix& result,
                         std::size_t begin, std::size_t inner) const {
        multiply_blocks<4>(other, result, begin, inner);
    }
    [[gnu::target("avx2")]]
    void multiply_wide(const BinaryMatrix &other, BinaryMatrix &result, std::size_t inner) const
    {
        multiply_blocks<8>(other, result, 0, inner);
    }
#endif
    // 行の連続部分を固定長に分け、アラインメントによらずまとめて XOR する。
    template<class... Sources>
    static void xor_words(std::uint64_t* dst, std::size_t n, Sources... src) noexcept {
        constexpr std::size_t block = 2;
        while (n >= block) {
            std::uint64_t a[block]{};
            auto add = [&](const std::uint64_t* p) {
                std::uint64_t b[block];
                std::memcpy(b, p, sizeof b);
                for (std::size_t i = 0; i < block; ++i) a[i] ^= b[i];
            };
            (add(src), ...);
            std::memcpy(dst, a, sizeof a);
            dst += block;
            ((src += block), ...);
            n -= block;
        }
        if (n) *dst = (*src ^ ...);
    }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    // 各バイトを8個ずつ複製し、位置ごとに異なるビットを文字に展開する。
    [[gnu::target("avx2")]]
    static void unpack_row_avx2(char* dst, const std::uint64_t* src, std::size_t words) noexcept {
        const auto repeat = _mm256_setr_epi64x(0, 0x0101010101010101LL,
                                               0x0202020202020202LL, 0x0303030303030303LL);
        const auto bit = _mm256_set1_epi64x(std::bit_cast<std::int64_t>(UINT64_C(0x8040201008040201)));
        for (std::size_t i = 0; i < words; ++i) {
            for (unsigned half = 0; half < 2; ++half) {
                const auto x = _mm256_set1_epi32(static_cast<int>(src[i] >> (half * 32)));
                const auto bytes = _mm256_shuffle_epi8(x, repeat);
                const auto ones = _mm256_cmpeq_epi8(_mm256_and_si256(bytes, bit), bit);
                const auto digits = _mm256_sub_epi8(_mm256_set1_epi8('0'), ones);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + i * 64 + half * 32), digits);
            }
        }
    }
    // 32文字分の比較結果を1ビットずつ取り出し、下位から順に並べる。
    [[gnu::target("avx2")]]
    static void pack_row_avx2(std::uint64_t* dst, const char* text, std::size_t words) noexcept {
        const auto one = _mm256_set1_epi8('1');
        for (std::size_t i = 0; i < words; ++i) {
            const auto* p = text + i * 64;
            const auto lo = _mm256_cmpeq_epi8(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p)), one);
            const auto hi = _mm256_cmpeq_epi8(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p + 32)), one);
            dst[i] = static_cast<std::uint32_t>(_mm256_movemask_epi8(lo))
                   | (static_cast<std::uint64_t>(_mm256_movemask_epi8(hi)) << 32);
        }
    }
    [[gnu::target("avx2")]]
    void apply_determinant_avx2(std::size_t first, std::size_t col, const std::uint64_t* table) noexcept {
        const auto word = col / 64, length = stride_ - word;
        for (auto row = first; row < rows_; ++row) {
            auto* dst = data_.data() + row * stride_ + word;
            const auto m = static_cast<std::uint32_t>(*dst >> (col % 64));
            if (!m) continue;
            const auto* a = table + (m & 255u) * stride_;
            const auto* b = table + (256 + ((m >> 8) & 255u)) * stride_;
            const auto* c = table + (512 + ((m >> 16) & 255u)) * stride_;
            const auto* d = table + (768 + (m >> 24)) * stride_;
            std::size_t j = 0;
            for (; j + 4 <= length; j += 4) {
                using V = __m256i;
                auto x = _mm256_loadu_si256(reinterpret_cast<const V*>(dst + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(a + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(b + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(c + j));
                x ^= _mm256_loadu_si256(reinterpret_cast<const V*>(d + j));
                _mm256_storeu_si256(reinterpret_cast<V*>(dst + j), x);
            }
            for (; j < length; ++j) dst[j] ^= a[j] ^ b[j] ^ c[j] ^ d[j];
        }
    }
#endif
    // 行列式は32列、それ以外は8列ずつ支点を集めて残りの行を一括更新する。
    enum class Elimination { determinant, rank, solve, inverse };
    template <Elimination Mode>
    static std::size_t eliminate_blocks(BinaryMatrix& work, BinaryMatrix* companion,
            std::vector<std::uint8_t>* rhs, std::vector<std::size_t>* pivots) {
        constexpr bool Det = Mode == Elimination::determinant;
        constexpr unsigned step = Det ? 32 : 8;
        constexpr unsigned full = Det ? 0xffffffffu : 255u;
        constexpr bool Inverse = Mode == Elimination::inverse;
        constexpr bool Reduced = Mode == Elimination::solve;
        const auto width = work.stride_;
        BinaryMatrix table(Det ? 0 : 256, work.cols_);
        BinaryMatrix extra(Inverse ? 256 : 0, work.cols_);
        std::uint8_t values[256]{};
        std::size_t rank = 0;
        for (std::size_t col = 0; col < work.cols_ && rank < work.rows_; col += step) {
            const auto word = col / 64;
            auto key = [&](std::size_t row) {
                return static_cast<unsigned>(work.data_[row * width + word] >> (col % 64)) & full;
            };
            auto add = [&](std::size_t row, std::size_t source) {
                if (Det) {
                    auto* dst = work.data_.data() + row * width + word;
                    xor_words(dst, width - word, dst, work.data_.data() + source * width + word);
                } else work.xor_suffix(row, source, word);
                if (Inverse) companion->xor_suffix(row, source, 0);
                if (rhs) (*rhs)[row] ^= (*rhs)[source];
            };
            const auto first = rank;
            std::size_t pivot[step]{};
            unsigned mask = 0;
            auto exchange = [&](std::size_t x, std::size_t y) {
                work.swap_rows(x, y);
                if (Inverse) companion->swap_rows(x, y);
                if (rhs) std::swap((*rhs)[x], (*rhs)[y]);
            };
            // 支点列を単位行列に保ち、独立な行を1回の走査で集める。
            auto next = rank;
            for (; next < work.rows_ && mask != full; ++next) {
                if (!key(next)) continue;
                for (auto bits = key(next) & mask; bits; bits &= bits - 1)
                    add(next, pivot[std::countr_zero(bits)]);
                const auto bits = key(next);
                if (!bits) continue;
                const auto i = std::countr_zero(bits);
                const auto bit = 1u << i;
                for (auto k = first; k < rank; ++k) if (key(k) & bit) add(k, next);
                exchange(rank, next);
                mask |= bit;
                pivot[i] = rank++;
            }
            // 未確定の右辺の行 i は列 i までしか使わない。支点は [0,next) から
            // 選んだので、下の行へ足すときも右辺の先頭 next ビットだけでよい。
            const auto active = (next + 63) / 64;
            // 正方行列で支点のない列があれば、後続の列を調べても正則にはならない。
            if ((Inverse || Det) && rank < std::min(col + step, work.cols_)) return rank;
            if (!mask) continue;
            // 階数だけなら支点行の並べ替えは不要。
            if (Mode == Elimination::solve || Inverse) {
                // 列順に戻す。交換で後ろに移る支点の位置だけを更新する。
                auto dest = first;
                for (auto bits = mask; bits; bits &= bits - 1) {
                    const auto i = std::countr_zero(bits);
                    const auto source = pivot[i];
                    pivot[std::countr_zero(key(dest) & mask)] = source;
                    exchange(dest, source);
                    pivot[i] = dest++;
                    if (pivots) pivots->push_back(col + static_cast<std::size_t>(i));
                }
            }
            // 下に消す係数がなければ、左右の表を作らず次の列へ進める。
            if (!Reduced) while (next < work.rows_ && !key(next)) ++next;
            if (!Reduced && next == work.rows_) continue;
            if (Det) {
                // ここまで来るのは32列すべてに支点があるときだけ。8列ずつ4表に分ける。
                constexpr std::size_t groups = 4, entries = 256;
                // 直接加算の回数を制限し、疎な場合だけ表の構築を省く。
                unsigned additions = 0;
                for (; next < work.rows_ && additions < 64; ++next) {
                    for (auto bits = key(next); bits; bits &= bits - 1) {
                        add(next, pivot[std::countr_zero(bits)]);
                        ++additions;
                    }
                }
                if (next == work.rows_) continue;
                if (table.empty()) table.reset(groups * entries, work.cols_);
                auto* base = table.data_.data() + word;
                for (unsigned g = 0; g < groups; ++g) {
                    auto* group = base + g * entries * width;
                    for (unsigned m = 1; m < entries; ++m) {
                        const auto p = pivot[g * 8 + std::countr_zero(m)];
                        xor_words(group + m * width, width - word, group + (m & (m - 1)) * width,
                                  work.data_.data() + p * width + word);
                    }
                }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
                if (width - word >= 4 && __builtin_cpu_supports("avx2")) {
                    work.apply_determinant_avx2(next, col, base);
                    continue;
                }
#endif
                for (auto row = next; row < work.rows_; ++row) {
                    const auto m = key(row);
                    if (!m) continue;
                    auto* dst = work.data_.data() + row * width + word;
                    xor_words(dst, width - word, dst,
                              base + (m & 255u) * width,
                              base + (256 + ((m >> 8) & 255u)) * width,
                              base + (512 + ((m >> 16) & 255u)) * width,
                              base + (768 + (m >> 24)) * width);
                }
                continue;
            }
            // 支点列が単位行列なので、そこに立つビットが加える行を直接指定する。
            for (unsigned s = 0; s != mask;) {
                s = (s - mask) & mask;
                const auto prev = s & (s - 1);
                const auto row = pivot[std::countr_zero(s)];
                auto fill = [&](BinaryMatrix& dst, const BinaryMatrix& src, std::size_t start, std::size_t end) {
                    xor_words(dst.data_.data() + s * width + start, end - start,
                              dst.data_.data() + prev * width + start, src.data_.data() + row * width + start);
                };
                fill(table, work, word, width);
                if (Inverse) fill(extra, *companion, 0, active);
                if (rhs) values[s] = values[prev] ^ (*rhs)[row];
            }
            // すでに調べた非支点行はこの範囲が0。前のブロックの支点行と未走査の行だけが残る。
            auto apply = [&](std::size_t begin, std::size_t end) {
                for (auto row = begin; row < end; ++row) {
                    const auto s = key(row) & mask;
                    if (!s) continue;
                    auto* out = work.data_.data() + row * width + word;
                    xor_words(out, width - word, out, table.data_.data() + s * width + word);
                    if (Inverse) {
                        auto* right = companion->data_.data() + row * width;
                        xor_words(right, active, right, extra.data_.data() + s * width);
                    }
                    if (rhs) (*rhs)[row] ^= values[s];
                }
            };
            if (Reduced) apply(0, first);
            apply(next, work.rows_);
        }
        // 逆行列では対角の各ブロックが単位行列。右端から順に解くと、
        // 左辺は係数を読むだけでよく、更新するのは右辺だけになる。
        if (Inverse) {
            // 前進消去の表を再利用し、隣り合う2組をまとめて上の行に反映する。
            auto build = [&](BinaryMatrix& dst, std::size_t col) {
                const unsigned count = 1u << std::min<std::size_t>(8, work.cols_ - col);
                for (unsigned s = 1; s < count; ++s) {
                    const auto prev = s & (s - 1);
                    const auto row = col + std::countr_zero(s);
                    xor_words(dst.data_.data() + s * width, width, dst.data_.data() + prev * width,
                              companion->data_.data() + row * width);
                }
            };
            for (auto end = work.cols_; end > 8;) {
                const auto right = (end - 1) / 8 * 8;
                const auto left = right - 8;
                auto key = [&](std::size_t row, std::size_t col) {
                    return (work.data_[row * width + col / 64] >> (col % 64)) & 255u;
                };
                // 更新先が少なければ、最大510行の表を埋めるより直接足す方が安い。
                // 右の組を左の組に反映してから上の行を解くため、行番号の降順で処理する。
                constexpr std::size_t threshold = 16;
                std::size_t targets[threshold], count = 0;
                end = left;
                for (std::size_t row = 0; row < right; ++row) {
                    if (!key(row, right) && (row >= left || !key(row, left))) continue;
                    targets[count++] = row;
                    if (count == threshold) break;
                }
                if (count < threshold) {
                    while (count) {
                        const auto row = targets[--count];
                        auto add = [&](std::size_t col) {
                            for (auto bits = key(row, col); bits; bits &= bits - 1)
                                companion->xor_suffix(row, col + std::countr_zero(bits), 0);
                        };
                        add(right);
                        if (row < left) add(left);
                    }
                    continue;
                }
                const auto first = targets[0];
                build(extra, right);
                // 左の8行を確定してから、その組合せを求める。
                for (auto row = left; row < right; ++row) {
                    const auto s = key(row, right);
                    for (std::size_t j = 0; j < width; ++j)
                        companion->data_[row * width + j] ^= extra.data_[s * width + j];
                }
                build(table, left);
                for (auto row = first; row < left; ++row) {
                    const auto lo = key(row, left), hi = key(row, right);
                    if (!(lo | hi)) continue;
                    auto* out = companion->data_.data() + row * width;
                    xor_words(out, width, out, table.data_.data() + lo * width,
                              extra.data_.data() + hi * width);
                }
            }
        }
        return rank;
    }
    static std::size_t eliminate(BinaryMatrix& work, BinaryMatrix* companion,
                                             std::vector<std::uint8_t>* rhs, bool reduced, std::vector<std::size_t>* pivots = nullptr) {
        if (pivots) pivots->reserve(std::min(work.rows_, work.cols_));
        if (!work.rows_ || !work.cols_) return 0;
        if (work.rows_ >= 512 && work.cols_ >= 64) {
            if (companion) return eliminate_blocks<Elimination::inverse>(work, companion, nullptr, nullptr);
            if (reduced) return eliminate_blocks<Elimination::solve>(work, nullptr, rhs, pivots);
            return eliminate_blocks<Elimination::rank>(work, nullptr, nullptr, nullptr);
        }
        std::size_t rank = 0;
        for (std::size_t col = 0; col < work.cols_ && rank < work.rows_; ++col) {
            const std::size_t word = col / 64;
            const std::uint64_t mask = std::uint64_t{1} << (col % 64);
            auto pivot = rank;
            while (pivot < work.rows_ && !(work.data_[pivot * work.stride_ + word] & mask)) ++pivot;
            if (pivot == work.rows_) continue;
            work.swap_rows(rank, pivot);
            if (companion) companion->swap_rows(rank, pivot);
            if (rhs) std::swap((*rhs)[rank], (*rhs)[pivot]);
            const auto first = reduced ? std::size_t{0} : rank + 1;
            for (auto row = first; row < work.rows_; ++row) if (row != rank && (work.data_[row * work.stride_ + word] & mask)) {
                // pivot行のそれ以前の列は0なのでword途中からでも既存pivotを壊さない。
                work.xor_suffix(row, rank, word);
                if (companion) companion->xor_suffix(row, rank, 0);
                if (rhs) (*rhs)[row] ^= (*rhs)[rank];
            }
            if (pivots) pivots->push_back(col);
            ++rank;
        }
        return rank;
    }
public:
    explicit BinaryMatrix(std::size_t rows = 0, std::size_t cols = 0)
        : rows_(rows), cols_(cols), stride_(stride_for(cols)), data_(storage_size(rows, stride_)) {}
    BinaryMatrix(const BinaryMatrix&) = default;
    BinaryMatrix& operator=(const BinaryMatrix& other) { if (this != &other) { BinaryMatrix copy(other); swap(copy); } return *this; }
    BinaryMatrix(BinaryMatrix&& other) noexcept { swap(other); }
    BinaryMatrix& operator=(BinaryMatrix&& other) noexcept { if (this != &other) { clear(); swap(other); } return *this; }
    void swap(BinaryMatrix& other) noexcept { std::swap(rows_, other.rows_); std::swap(cols_, other.cols_); std::swap(stride_, other.stride_); data_.swap(other.data_); }
    friend void swap(BinaryMatrix& a, BinaryMatrix& b) noexcept { a.swap(b); }
    std::size_t rows() const noexcept { return rows_; }
    std::size_t cols() const noexcept { return cols_; }
    bool empty() const noexcept { return !rows_ || !cols_; }
    std::span<const std::uint64_t> row_words(std::size_t row) const {
        check_row(row); if (!stride_) return {};
        return std::span<const std::uint64_t>(data_).subspan(row * stride_, stride_);
    }
    bool test(std::size_t row, std::size_t col) const { check_position(row, col); return ((data_[row * stride_ + col / 64] >> (col % 64)) & 1) != 0; }
    bool operator()(std::size_t row, std::size_t col) const { return test(row, col); }
    BinaryMatrix& set(std::size_t row, std::size_t col, bool value = true) {
        check_position(row, col); auto& word = data_[row * stride_ + col / 64]; const auto mask = std::uint64_t{1} << (col % 64);
        if (value) word |= mask; else word &= ~mask; return *this;
    }
    std::string row_string(std::size_t row) const
    {
        const auto words = row_words(row);
        static constexpr auto bytes = [] {
            struct Table { char digits[256][8]; };
            Table table{};
            for (unsigned i = 0; i < 256; ++i)
                for (unsigned j = 0; j < 8; ++j)
                    table.digits[i][j] = static_cast<char>('0' + ((i >> j) & 1U));
            return table;
        }();
        std::string result(cols_, '0');
        std::size_t col = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (cols_ >= 64 && __builtin_cpu_supports("avx2")) {
            col = cols_ / 64 * 64;
            unpack_row_avx2(result.data(), words.data(), col / 64);
        }
#endif
        for (; cols_ - col >= 8; col += 8)
        {
            const auto byte = (words[col / 64] >> (col % 64)) & 255;
            std::memcpy(result.data() + col, bytes.digits[byte], 8);
        }
        for (; col < cols_; ++col)
            result[col] = ((words[col / 64] >> (col % 64)) & 1) ? '1' : '0';
        return result;
    }
    BinaryMatrix &set_row(std::size_t row, std::string_view bits)
    {
        check_row(row);
        check_bits(bits);
        std::size_t word = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (cols_ >= 64 && __builtin_cpu_supports("avx2")) {
            word = cols_ / 64;
            pack_row_avx2(data_.data() + row * stride_, bits.data(), word);
        }
#endif
        for (; word < stride_; ++word)
        {
            const auto start = word * 64;
            const auto length = std::min<std::size_t>(64, cols_ - start);
            std::uint64_t packed = 0;
            std::size_t i = 0;
            if constexpr (sizeof(std::uint64_t) == 8 && std::endian::native == std::endian::little && '0' % 2 == 0)
            {
                // 8文字の最下位ビットを、左から順に積の上位バイトのbit 0..7へ集める。
                for (; i + 8 <= length; i += 8)
                {
                    std::uint64_t chunk;
                    std::memcpy(&chunk, bits.data() + start + i, sizeof(chunk));
                    const auto byte = ((chunk & UINT64_C(0x0101010101010101)) * UINT64_C(0x0102040810204080)) >> 56;
                    packed |= byte << i;
                }
            }
            for (; i < length; ++i)
                packed |= std::uint64_t{bits[start + i] == '1'} << i;
            data_[row * stride_ + word] = packed;
        }
        return *this;
    }
    BinaryMatrix& flip(std::size_t row, std::size_t col) { check_position(row, col); data_[row * stride_ + col / 64] ^= std::uint64_t{1} << (col % 64); return *this; }
    void swap_rows(std::size_t a, std::size_t b) {
        check_row(a); check_row(b); if (a == b) return;
        for (std::size_t word = 0; word < stride_; ++word) std::swap(data_[a * stride_ + word], data_[b * stride_ + word]);
    }
    void xor_rows(std::size_t target, std::size_t source, std::size_t first_col = 0) {
        check_row(target); check_row(source);
#ifndef SKIP_RUNTIME_CHECKS
        if (first_col > cols_) throw std::out_of_range("BinaryMatrix first column");
#endif
        if (first_col == cols_) return;
        const auto first_word = first_col / 64;
        data_[target * stride_ + first_word] ^= data_[source * stride_ + first_word] & (~std::uint64_t{0} << (first_col % 64));
        xor_suffix(target, source, first_word + 1);
    }
    static BinaryMatrix identity(std::size_t n) { BinaryMatrix result(n, n); for (std::size_t i = 0; i < n; ++i) result.data_[i * result.stride_ + i / 64] |= std::uint64_t{1} << (i % 64); return result; }
    BinaryMatrix transpose() const {
        BinaryMatrix result(cols_, rows_); if (empty()) return result;
        if (cols_ == 1)
        {
            for (std::size_t word = 0; word < result.stride_; ++word)
            {
                const auto start = word * 64;
                const auto length = std::min<std::size_t>(64, rows_ - start);
                std::uint64_t packed = 0;
                for (std::size_t i = 0; i < length; ++i)
                    packed |= data_[start + i] << i;
                result.data_[word] = packed;
            }
            return result;
        }
        for (std::size_t row = 0; row < rows_; ++row) for (std::size_t col = 0; col < cols_; ++col)
            if ((data_[row * stride_ + col / 64] >> (col % 64)) & 1) result.data_[col * result.stride_ + row / 64] |= std::uint64_t{1} << (row % 64);
        return result;
    }
    BinaryMatrix multiply(const BinaryMatrix& other) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (cols_ != other.rows_) throw std::invalid_argument("BinaryMatrix product shape");
#endif
        BinaryMatrix result(rows_, other.cols_); if (!rows_ || !cols_ || !other.cols_) return result;
        if (other.cols_ >= 16)
        {
            std::size_t begin = 0;
            const std::size_t inner = rows_ >= 64 ? cols_ / 16 * 16 : 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
            if (rows_ >= 1024 && cols_ >= 512 && other.stride_ >= 16 && __builtin_cpu_supports("avx2"))
            {
                begin = cols_ / 64 * 64;
                multiply_panels(other, result, begin);
            }
            else if (rows_ >= 1536 && other.stride_ >= 8 && cols_ >= 64 && __builtin_cpu_supports("avx2"))
            {
                begin = cols_ / 64 * 64;
                multiply_wide(other, result, begin);
            }
#endif
            if (begin < inner) {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
                if (other.stride_ >= 4 && __builtin_cpu_supports("avx2"))
                    multiply_narrow(other, result, begin, inner);
                else
#endif
                    multiply_blocks<4>(other, result, begin, inner);
            }
            if (inner == cols_) return result;
            // 表に含めなかった列は、1の位置に対応する右行列の行だけを足す。
            for (std::size_t row = 0; row < rows_; ++row)
            {
                auto *out = result.data_.data() + row * other.stride_;
                for (std::size_t w = inner / 64; w < stride_; ++w)
                {
                    auto bits = data_[row * stride_ + w];
                    if (w == inner / 64) bits &= ~std::uint64_t{0} << (inner % 64);
                    while (bits)
                    {
                        const auto index = w * 64 + static_cast<std::size_t>(std::countr_zero(bits));
                        const auto *source = other.data_.data() + index * other.stride_;
                        for (std::size_t j = 0; j < other.stride_; ++j)
                            out[j] ^= source[j];
                        bits &= bits - 1;
                    }
                }
            }
            return result;
        }
        const auto transposed = other.transpose();
        for (std::size_t row = 0; row < rows_; ++row) for (std::size_t col = 0; col < other.cols_; ++col)
            if (/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::bitset_intersection_parity_words(data_.data() + row * stride_, transposed.data_.data() + col * transposed.stride_, stride_))
                result.data_[row * result.stride_ + col / 64] |= std::uint64_t{1} << (col % 64);
        return result;
    }
    BinaryMatrix operator*(const BinaryMatrix& other) const { return multiply(other); }
    BinaryMatrix& operator*=(const BinaryMatrix& other) { auto result = multiply(other); swap(result); return *this; }
    BinaryMatrix& operator+=(const BinaryMatrix& other) { check_same_shape(other); for (std::size_t i = 0; i < data_.size(); ++i) data_[i] ^= other.data_[i]; return *this; }
    BinaryMatrix& operator^=(const BinaryMatrix& other) { return *this += other; }
    friend BinaryMatrix operator+(BinaryMatrix a, const BinaryMatrix& b) { a += b; return a; }
    friend BinaryMatrix operator^(BinaryMatrix a, const BinaryMatrix& b) { a ^= b; return a; }
    bool operator==(const BinaryMatrix& other) const noexcept { return rows_ == other.rows_ && cols_ == other.cols_ && data_ == other.data_; }
    BinaryMatrix pow(std::uint64_t exponent) const {
        check_square(); auto result = identity(rows_); if (!exponent || !rows_) return result;
        auto base = *this;
        while (exponent) { if (exponent & 1) result *= base; exponent >>= 1; if (exponent) base *= base; }
        return result;
    }
private:
    struct WordBasis {
        std::uint64_t pivot[64]{};
        std::size_t count = 0;
        void insert(std::uint64_t bits) {
            while (bits) {
                auto& row = pivot[std::countr_zero(bits)];
                if (!row) {
                    row = bits;
                    ++count;
                    return;
                }
                bits ^= row;
            }
        }
    };
public:
    template<class NextRow>
    static std::size_t rank_from_rows(std::size_t rows, std::size_t cols, NextRow&& next_row) {
        if (!rows || !cols) return 0;
        if (cols <= 64) {
            WordBasis basis;
            BinaryMatrix row(1, cols);
            // 階数が確定しても全行を取得・検査し、不要になったビット変換だけを省く。
            for (std::size_t i = 0; i < rows; ++i) {
                if (basis.count == cols) {
                    row.check_bits(next_row());
                } else {
                    row.set_row(0, next_row());
                    basis.insert(row.data_[0]);
                }
            }
            return basis.count;
        }
        BinaryMatrix work(rows, cols);
        for (std::size_t i = 0; i < rows; ++i) work.set_row(i, next_row());
        return eliminate(work, nullptr, nullptr, false);
    }
    std::size_t rank() const {
        if (stride_ == 1) {
            WordBasis basis;
            for (auto bits : data_) {
                basis.insert(bits);
                if (basis.count == cols_) break;
            }
            return basis.count;
        }
        auto work = *this;
        return eliminate(work, nullptr, nullptr, false);
    }
    bool determinant() const {
        check_square();
        if (rows_ < 512) return rank() == rows_;
        auto work = *this;
        return eliminate_blocks<Elimination::determinant>(work, nullptr, nullptr, nullptr) == rows_;
    }
    std::optional<BinaryMatrix> inverse() const {
        check_square(); auto work = *this, result = identity(rows_);
        if (eliminate(work, &result, nullptr, true) != rows_) return std::nullopt;
        return result;
    }
    std::optional<LinearSolution> solve(std::span<const std::uint8_t> rhs) const;
    void reset(std::size_t rows = 0, std::size_t cols = 0) { BinaryMatrix next(rows, cols); swap(next); }
    void clear() noexcept { data_.clear(); rows_ = cols_ = stride_ = 0; }
};

struct BinaryMatrix::LinearSolution {
    std::vector<std::uint8_t> particular;
    BinaryMatrix kernel;
    std::vector<std::size_t> pivot_columns;
    LinearSolution() = default;
    LinearSolution(std::vector<std::uint8_t> value, BinaryMatrix basis, std::vector<std::size_t> pivots)
        : particular(std::move(value)), kernel(std::move(basis)), pivot_columns(std::move(pivots)) {}
    LinearSolution(const LinearSolution&) = default;
    LinearSolution& operator=(const LinearSolution& other) { if (this != &other) { LinearSolution copy(other); swap(copy); } return *this; }
    LinearSolution(LinearSolution&& other) noexcept { swap(other); }
    LinearSolution& operator=(LinearSolution&& other) noexcept {
        if (this != &other) { particular.clear(); kernel.clear(); pivot_columns.clear(); swap(other); } return *this;
    }
    void swap(LinearSolution& other) noexcept { particular.swap(other.particular); kernel.swap(other.kernel); pivot_columns.swap(other.pivot_columns); }
    friend void swap(LinearSolution& a, LinearSolution& b) noexcept { a.swap(b); }
};

inline std::optional<BinaryMatrix::LinearSolution> BinaryMatrix::solve(std::span<const std::uint8_t> rhs) const {
#ifndef SKIP_RUNTIME_CHECKS
    if (rhs.size() != rows_) throw std::invalid_argument("BinaryMatrix rhs length");
#endif
    if (!cols_) {
        for (std::size_t row = 0; row < rows_; ++row) {
#ifndef SKIP_RUNTIME_CHECKS
            if (rhs[row] > 1) throw std::invalid_argument("BinaryMatrix rhs bit");
#endif
            if (rhs[row]) return std::nullopt;
        }
        return LinearSolution{};
    }
    std::vector<std::uint8_t> values(rows_);
    for (std::size_t i = 0; i < rows_; ++i) {
#ifndef SKIP_RUNTIME_CHECKS
        if (rhs[i] > 1) throw std::invalid_argument("BinaryMatrix rhs bit");
#endif
        values[i] = rhs[i];
    }
    auto work = *this; std::vector<std::size_t> pivots; const auto rank = eliminate(work, nullptr, &values, true, &pivots);
    for (auto row = rank; row < rows_; ++row) if (values[row]) return std::nullopt;
    LinearSolution result{std::vector<std::uint8_t>(cols_), BinaryMatrix(cols_ - rank, cols_), std::move(pivots)};
    for (std::size_t row = 0; row < rank; ++row) result.particular[result.pivot_columns[row]] = values[row];
    std::size_t pivot = 0, basis = 0;
    for (std::size_t col = 0; col < cols_; ++col) {
        if (pivot < rank && result.pivot_columns[pivot] == col) { ++pivot; continue; }
        result.kernel.set(basis, col);
        for (std::size_t row = 0; row < rank; ++row) if (work.test(row, col)) result.kernel.set(basis, result.pivot_columns[row]);
        ++basis;
    }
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

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
int main() {
    std::size_t n{},m{};verify_in>>n>>m;
    BinaryMatrix a(n,m);
    for(std::size_t i=0;i<n;++i){std::string row;verify_in>>row;a.set_row(i,row);}
    std::string text;verify_in>>text;
    std::vector<std::uint8_t>rhs(n);for(std::size_t i=0;i<n;++i)rhs[i]=text[i]=='1';
    const auto result=a.solve(rhs);
    if(!result){verify_out<<-1<<'\n';return 0;}
    verify_out<<result->kernel.rows()<<'\n';
    for(const auto bit:result->particular){verify_out<<(bit?'1':'0');}verify_out<<'\n';
    for(std::size_t i=0;i<result->kernel.rows();++i){for(std::size_t j=0;j<m;++j)verify_out<<(result->kernel.test(i,j)?'1':'0');verify_out<<'\n';}
}
