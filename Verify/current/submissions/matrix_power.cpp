#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 2bea9bacf1e5ed6fd417e4000d49ba0943133747453a4a6c75d03ad336b8fd6d
// Verify: https://judge.yosupo.jp/problem/pow_of_matrix
// Submission: https://judge.yosupo.jp/submission/426910

// Library: Math/Matrix_Power.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（同伴行列と有理標準形）: https://cspages.ucalgary.ca/~eberly/Research/Papers/frobenius_report.pdf#page=2
// 参考（同梱の行列積）: https://doi.org/10.1007/BF02165411
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/matrix_power.md
//
// API一覧
// MatrixPowerMod<Mod>(a,k): 正方行列 a の k 乗を返す。0 乗は単位行列。
// MatrixPowerApplyMod<Mod>(a,k,v): 長さ n の列ベクトル v に a の k 乗を掛ける。
// a は n 次の Matrix<uint32_t>、v は span<const uint32_t>。全成分は Mod 未満。k は uint64_t。
// Mod は正の uint32_t（既定 998244353）。合成数も可。時間は最悪 O(1+n^3 log(k+2))、領域は O(1+n^2)。
// 2^30 以下の素数では、分解できた行列の累乗と全ベクトル照会が O(1+n^3+n^2 log(k+2)) 時間。
//
// [同梱Matrix]
// Matrix<T>: 行優先の連続vectorで所有する行列。Tはコピー可能で0/1構築・必要な環演算を提供する。
// 計算量はTの演算・コピーをO(1)として数える。
// Matrix()/Matrix(r,c,value=T{0}): 0x0/指定形状の一様行列。O(1)/O(r*c)時間・領域。
// Matrix(r,c,vector<T>): 値で受け取ったvectorを所有。move時O(1)、copy時O(r*c)。行リスト{{...},...}はO(r*c)でコピー。
// 行リストは全行同じ長さ、flat vectorはr*c要素。0行・0列も可。内部容量上限は検査省略時も維持。
// rows()/cols()/size()/empty(): 行数/列数/全要素数/要素数0かをO(1)で返す。
// operator()(r,c): 要素の参照。row(r): 行の非所有span。values(): 全値の非所有span。各O(1)。
// rowの列添字はspanと同じく範囲内を渡す。行列の代入・swap・破棄で非所有参照は無効になる。
// copy/move/代入/swap: 独立コピー/所有移譲。コピーO(r*c)、move/swapはO(1)、移動元は0x0。
// +=/-=/+/-: 同形行列の加減。O(r*c)。==/!=は形状と値を比較する。
// */*=: (r,k)*(k,c)の行列積。O(r*c*(1+k))時間・O(r*c)追加領域。入力は変更しない（*=は左辺を更新）。
// MatrixProductMod<Mod>(a,b): uint32_tの剰余行列の積。Mod>0、入力の各係数はMod未満。
// O(r*c*(1+k))時間・O(1+r*c)追加領域。入力検査にO(r*k+k*c)時間を加える。
// transposed(): 転置の独立コピー。O(r*c)時間・領域。assign(r,c,value): 新しい一様行列へ置換する。
// MatrixIdentity<T>(n): nxn単位行列。O(n²)。MatrixPower(a,k): 正方行列の非負整数乗、O(n³ log(k+2))。
// MatrixApply(a,x): a*xの列ベクトルを返す。O(rows*(1+cols))時間・O(rows)領域。
// boolには専用のGF2係数型等を用意する。係数演算は正確な環の演算が前提。固定幅整数の演算オーバーフローや浮動小数点誤差は利用側で管理する。

// GCC/x86のuint32_t行列積は、対応CPUでAVX2を使う。unsignedの積と加算は通常版と同じmod 2^32。
// SIRKIT_DISABLE_SIMDで専用実装とCPU判定を除外する。小さい行列・他の型・非対応CPU/コンパイラは標準ループ。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#include <bit>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <immintrin.h>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_MATRIX_U32_SIMD_DETAIL_DEFINED
#define SIRKIT_MATRIX_U32_SIMD_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline bool matrix_u32_avx2_available() noexcept { return __builtin_cpu_supports("avx2")!=0; }

template<std::uint32_t Mod, std::size_t Terms, std::size_t Rows>
__attribute__((target("avx2"), optimize("O3,unroll-loops"))) inline void matrix_mod_block_avx2(
    const std::uint32_t *left, const std::uint32_t *packed_right, std::uint32_t *output,
    std::size_t inner, std::size_t columns, std::size_t count)
{
    __m256i lo_even[Rows]{}, lo_odd[Rows]{}, hi_even[Rows]{}, hi_odd[Rows]{};
    const auto mask = _mm256_set1_epi64x(0xffffffff);
    for (std::size_t start = 0; start < count;)
    {
        const auto end = start + std::min(Terms, count - start);
        __m256i even[Rows]{}, odd[Rows]{};
        for (auto k = start; k < end; ++k)
        {
            const auto rhs = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(packed_right + k * 8));
            const auto high = _mm256_srli_epi64(rhs, 32);
            for (std::size_t r = 0; r < Rows; ++r)
            {
                const auto lhs = _mm256_set1_epi32(std::bit_cast<std::int32_t>(left[r * inner + k]));
                even[r] = _mm256_add_epi64(even[r], _mm256_mul_epu32(lhs, rhs));
                odd[r] = _mm256_add_epi64(odd[r], _mm256_mul_epu32(lhs, high));
            }
        }
        // 各区間の和を上下32ビットに分ける。512項までなら片側ずつ64ビットに収まる。
        for (std::size_t r = 0; r < Rows; ++r)
        {
            lo_even[r] = _mm256_add_epi64(lo_even[r], _mm256_and_si256(even[r], mask));
            lo_odd[r] = _mm256_add_epi64(lo_odd[r], _mm256_and_si256(odd[r], mask));
            hi_even[r] = _mm256_add_epi64(hi_even[r], _mm256_srli_epi64(even[r], 32));
            hi_odd[r] = _mm256_add_epi64(hi_odd[r], _mm256_srli_epi64(odd[r], 32));
        }
        start = end;
    }
    // (Mod-1) * (2^32 mod Mod) <= 2^62。下位の和と前の剰余を足してもオーバーフローしない。
    constexpr auto radix = (std::uint64_t{1} << 32) % Mod;
    for (std::size_t r = 0; r < Rows; ++r)
    {
        std::uint64_t even_low[4], odd_low[4], even_high[4], odd_high[4];
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(even_low), lo_even[r]);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(odd_low), lo_odd[r]);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(even_high), hi_even[r]);
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(odd_high), hi_odd[r]);
        for (std::size_t lane = 0; lane < 4; ++lane)
        {
            auto *destination = output + r * columns + 2 * lane;
            destination[0] = (even_high[lane] % Mod * radix + even_low[lane] + destination[0]) % Mod;
            destination[1] = (odd_high[lane] % Mod * radix + odd_low[lane] + destination[1]) % Mod;
        }
    }
}
inline constexpr std::size_t matrix_mod_strassen_leaf = 256;

template<std::uint32_t Mod, bool Subtract>
__attribute__((target("avx2"))) inline void matrix_mod_combine_avx2(std::uint32_t *out, std::size_t out_stride,
                               const std::uint32_t *a, std::size_t a_stride,
                               const std::uint32_t *b, std::size_t b_stride, std::size_t n)
{
    const auto modulus = _mm256_set1_epi32(static_cast<int>(Mod));
    const auto sign = _mm256_set1_epi32(std::numeric_limits<std::int32_t>::min());
    const auto limit = _mm256_set1_epi32(std::bit_cast<std::int32_t>((Mod - 1) ^ 0x80000000U));
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto *left = a + i * a_stride;
        const auto *right = b + i * b_stride;
        auto *destination = out + i * out_stride;
        for (std::size_t j = 0; j < n; j += 8)
        {
            const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(left + j));
            const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(right + j));
            __m256i z;
            if constexpr (Subtract)
            {
                const auto wrap = _mm256_cmpgt_epi32(y, x);
                z = _mm256_add_epi32(_mm256_sub_epi32(x, y), _mm256_and_si256(wrap, modulus));
            }
            else
            {
                const auto sum = _mm256_add_epi32(x, y);
                const auto wrap = _mm256_cmpgt_epi32(_mm256_xor_si256(sum, sign), limit);
                z = _mm256_sub_epi32(sum, _mm256_and_si256(wrap, modulus));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i *>(destination + j), z);
        }
    }
}

template<std::uint32_t Mod, std::size_t Terms>
__attribute__((target("avx2"))) inline void matrix_mod_strassen_avx2(
    const std::uint32_t *a, std::size_t as, const std::uint32_t *b, std::size_t bs,
    std::uint32_t *c, std::size_t cs, std::size_t n, std::uint32_t *work)
{
    constexpr std::size_t leaf = matrix_mod_strassen_leaf;
    if (n <= leaf)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            std::fill_n(c + i * cs, n, 0);
        }
        std::array<std::uint32_t, leaf * 8> packed;
        for (std::size_t j = 0; j < n; j += 8)
        {
            for (std::size_t k = 0; k < n; ++k)
            {
                std::copy_n(b + k * bs + j, 8, packed.data() + k * 8);
            }
            for (std::size_t i = 0; i < n; i += 2)
            {
                matrix_mod_block_avx2<Mod, Terms, 2>(a + i * as, packed.data(), c + i * cs + j, as, cs, n);
            }
        }
        return;
    }
    const auto h = n / 2;
    // 一段で h×h の行列3枚を使い、残りの領域を7回の子呼び出しで再利用する。
    auto *x = work;
    auto *y = x + h * h;
    auto *p = y + h * h;
    auto *next = p + h * h;
    const auto *a11 = a, *a12 = a + h, *a21 = a + h * as, *a22 = a21 + h;
    const auto *b11 = b, *b12 = b + h, *b21 = b + h * bs, *b22 = b21 + h;
    auto *c11 = c, *c12 = c + h, *c21 = c + h * cs, *c22 = c21 + h;

    // 7個の積を順に求め、必要な出力ブロックへ直ちに加減する。
    matrix_mod_combine_avx2<Mod, false>(x, h, a11, as, a22, as, h);
    matrix_mod_combine_avx2<Mod, false>(y, h, b11, bs, b22, bs, h);
    matrix_mod_strassen_avx2<Mod, Terms>(x, h, y, h, c11, cs, h, next);
    for (std::size_t i = 0; i < h; ++i)
    {
        std::copy_n(c11 + i * cs, h, c22 + i * cs);
    }

    matrix_mod_combine_avx2<Mod, false>(x, h, a21, as, a22, as, h);
    matrix_mod_strassen_avx2<Mod, Terms>(x, h, b11, bs, c21, cs, h, next);
    matrix_mod_combine_avx2<Mod, true>(c22, cs, c22, cs, c21, cs, h);

    matrix_mod_combine_avx2<Mod, true>(y, h, b12, bs, b22, bs, h);
    matrix_mod_strassen_avx2<Mod, Terms>(a11, as, y, h, c12, cs, h, next);
    matrix_mod_combine_avx2<Mod, false>(c22, cs, c22, cs, c12, cs, h);

    matrix_mod_combine_avx2<Mod, true>(y, h, b21, bs, b11, bs, h);
    matrix_mod_strassen_avx2<Mod, Terms>(a22, as, y, h, p, h, h, next);
    matrix_mod_combine_avx2<Mod, false>(c11, cs, c11, cs, p, h, h);
    matrix_mod_combine_avx2<Mod, false>(c21, cs, c21, cs, p, h, h);

    matrix_mod_combine_avx2<Mod, false>(x, h, a11, as, a12, as, h);
    matrix_mod_strassen_avx2<Mod, Terms>(x, h, b22, bs, p, h, h, next);
    matrix_mod_combine_avx2<Mod, true>(c11, cs, c11, cs, p, h, h);
    matrix_mod_combine_avx2<Mod, false>(c12, cs, c12, cs, p, h, h);

    matrix_mod_combine_avx2<Mod, true>(x, h, a21, as, a11, as, h);
    matrix_mod_combine_avx2<Mod, false>(y, h, b11, bs, b12, bs, h);
    matrix_mod_strassen_avx2<Mod, Terms>(x, h, y, h, p, h, h, next);
    matrix_mod_combine_avx2<Mod, false>(c22, cs, c22, cs, p, h, h);

    matrix_mod_combine_avx2<Mod, true>(x, h, a12, as, a22, as, h);
    matrix_mod_combine_avx2<Mod, false>(y, h, b21, bs, b22, bs, h);
    matrix_mod_strassen_avx2<Mod, Terms>(x, h, y, h, p, h, h, next);
    matrix_mod_combine_avx2<Mod, false>(c11, cs, c11, cs, p, h, h);
}

__attribute__((target("avx2"))) inline void matrix_u32_tiled_avx2(
    const std::uint32_t* left,const std::uint32_t* right,std::uint32_t* output,
    std::size_t rows,std::size_t inner,std::size_t columns) noexcept {
    constexpr std::size_t tile=32;
    const auto vector_end=columns-columns%8;
    for(std::size_t row_begin=0;row_begin<rows;) {
        const auto row_end=row_begin+std::min(std::size_t{4},rows-row_begin);
        for(std::size_t begin=0;begin<inner;) {
            const auto end=begin+std::min(tile,inner-begin);
            for(std::size_t i=row_begin;i<row_end;++i) {
            auto* destination=output+i*columns;
            std::size_t j=0;
            for(;vector_end-j>=32;j+=32) {
                __m256i s0,s1,s2,s3;
                if(begin==0) {s0=_mm256_setzero_si256();s1=s0;s2=s0;s3=s0;}
                else {
                    s0=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination+j));
                    s1=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination+j+8));
                    s2=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination+j+16));
                    s3=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination+j+24));
                }
                for(std::size_t k=begin;k<end;++k) {
                    const auto coefficient=_mm256_set1_epi32(std::bit_cast<std::int32_t>(left[i*inner+k]));
                    const auto* input=right+k*columns+j;
                    s0=_mm256_add_epi32(s0,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(input))));
                    s1=_mm256_add_epi32(s1,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(input+8))));
                    s2=_mm256_add_epi32(s2,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(input+16))));
                    s3=_mm256_add_epi32(s3,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(input+24))));
                }
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j),s0);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+8),s1);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+16),s2);
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+24),s3);
            }
            for(;j<vector_end;j+=8) {
                auto sum=begin==0?_mm256_setzero_si256():_mm256_loadu_si256(reinterpret_cast<const __m256i*>(destination+j));
                for(std::size_t k=begin;k<end;++k) {
                    const auto coefficient=_mm256_set1_epi32(std::bit_cast<std::int32_t>(left[i*inner+k]));
                    sum=_mm256_add_epi32(sum,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(right+k*columns+j))));
                }
                _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j),sum);
            }
            for(;j<columns;++j) {
                std::uint32_t sum=begin==0?0:destination[j];
                for(std::size_t k=begin;k<end;++k)sum+=left[i*inner+k]*right[k*columns+j];
                destination[j]=sum;
            }
            }
            begin=end;
        }
        row_begin=row_end;
    }
}
__attribute__((target("avx2"))) inline void matrix_u32_accumulate_avx2(
    const std::uint32_t* left,const std::uint32_t* right,std::uint32_t* output,
    std::size_t rows,std::size_t inner,std::size_t columns) noexcept {
    const auto vector_end=columns-columns%8;
    for(std::size_t i=0;i<rows;++i) {
        auto* destination=output+i*columns;
        std::size_t j=0;
        for(;vector_end-j>=32;j+=32) {
            auto s0=_mm256_setzero_si256(),s1=s0,s2=s0,s3=s0;
            for(std::size_t k=0;k<inner;++k) {
                const auto coefficient=_mm256_set1_epi32(std::bit_cast<std::int32_t>(left[i*inner+k]));
                const auto* source=right+k*columns+j;
                s0=_mm256_add_epi32(s0,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(source))));
                s1=_mm256_add_epi32(s1,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(source+8))));
                s2=_mm256_add_epi32(s2,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(source+16))));
                s3=_mm256_add_epi32(s3,_mm256_mullo_epi32(coefficient,_mm256_loadu_si256(reinterpret_cast<const __m256i*>(source+24))));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j),s0);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+8),s1);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+16),s2);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j+24),s3);
        }
        for(;j<vector_end;j+=8) {
            auto sum=_mm256_setzero_si256();
            for(std::size_t k=0;k<inner;++k) {
                const auto coefficient=_mm256_set1_epi32(std::bit_cast<std::int32_t>(left[i*inner+k]));
                const auto values=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(right+k*columns+j));
                sum=_mm256_add_epi32(sum,_mm256_mullo_epi32(coefficient,values));
            }
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(destination+j),sum);
        }
        for(;j<columns;++j) {
            std::uint32_t sum=0;
            for(std::size_t k=0;k<inner;++k)sum+=left[i*inner+k]*right[k*columns+j];
            destination[j]=sum;
        }
    }
}
}
#endif
#endif

#ifndef SIRKIT_MATRIX_DEFINED
#define SIRKIT_MATRIX_DEFINED
template<class T>
class Matrix {
    static_assert(!std::is_same_v<T,bool>,"Matrix<bool>: provide a coefficient type instead of vector<bool>");
    std::size_t rows_=0,columns_=0;
    std::vector<T> values_;
    static std::size_t area(std::size_t rows,std::size_t columns) {
        if(columns&&rows>std::vector<T>{}.max_size()/columns)
            throw std::length_error("Matrix: dimensions overflow");
        return rows*columns;
    }
public:
    using value_type=T;
    using size_type=std::size_t;
    Matrix()=default;
    Matrix(size_type rows,size_type columns,const T& value=T{0})
        :rows_(rows),columns_(columns),values_(area(rows,columns),value){}
    Matrix(size_type rows,size_type columns,std::vector<T> values)
        :rows_(rows),columns_(columns),values_(std::move(values)) {
        const auto expected=area(rows,columns);
#ifndef SKIP_RUNTIME_CHECKS
        if(values_.size()!=expected)throw std::invalid_argument("Matrix: flat size mismatch");
#else
        (void)expected;
#endif
    }
    Matrix(std::initializer_list<std::initializer_list<T>> rows)
        :rows_(rows.size()),columns_(rows.size()?rows.begin()->size():0) {
        values_.reserve(area(rows_,columns_));
        for(const auto& row:rows) {
#ifndef SKIP_RUNTIME_CHECKS
            if(row.size()!=columns_)throw std::invalid_argument("Matrix: ragged rows");
#endif
            values_.insert(values_.end(),row.begin(),row.end());
        }
    }
    Matrix(const Matrix&)=default;
    Matrix(Matrix&& other) noexcept
        :rows_(std::exchange(other.rows_,0)),columns_(std::exchange(other.columns_,0)),
         values_(std::move(other.values_)) { other.values_.clear(); }
    Matrix& operator=(Matrix other) noexcept { swap(other);return *this; }
    void swap(Matrix& other) noexcept {
        std::swap(rows_,other.rows_);std::swap(columns_,other.columns_);values_.swap(other.values_);
    }
    friend void swap(Matrix& a,Matrix& b) noexcept { a.swap(b); }
    size_type rows()const noexcept{return rows_;}
    size_type cols()const noexcept{return columns_;}
    size_type size()const noexcept{return values_.size();}
    bool empty()const noexcept{return values_.empty();}
    std::span<T> values()noexcept{return {values_.data(),values_.size()};}
    std::span<const T> values()const noexcept{return {values_.data(),values_.size()};}
    std::span<T> row(size_type index) {
#ifndef SKIP_RUNTIME_CHECKS
        if(index>=rows_)throw std::out_of_range("Matrix::row: index");
#endif
        const auto offset=index*columns_;
        return {offset?values_.data()+offset:values_.data(),columns_};
    }
    std::span<const T> row(size_type index)const {
#ifndef SKIP_RUNTIME_CHECKS
        if(index>=rows_)throw std::out_of_range("Matrix::row: index");
#endif
        const auto offset=index*columns_;
        return {offset?values_.data()+offset:values_.data(),columns_};
    }
    T& operator()(size_type row_index,size_type column_index) {
#ifndef SKIP_RUNTIME_CHECKS
        if(row_index>=rows_||column_index>=columns_)throw std::out_of_range("Matrix: index");
#endif
        return values_[row_index*columns_+column_index];
    }
    const T& operator()(size_type row_index,size_type column_index)const {
#ifndef SKIP_RUNTIME_CHECKS
        if(row_index>=rows_||column_index>=columns_)throw std::out_of_range("Matrix: index");
#endif
        return values_[row_index*columns_+column_index];
    }
    void assign(size_type rows,size_type columns,const T& value=T{0}) {
        Matrix next(rows,columns,value);swap(next);
    }
    Matrix transposed()const {
        Matrix result(columns_,rows_);
        if(values_.empty())return result;
        for(size_type i=0;i<rows_;++i)
            for(size_type j=0;j<columns_;++j)result.values_[j*rows_+i]=values_[i*columns_+j];
        return result;
    }
    Matrix& operator+=(const Matrix& other) {
#ifndef SKIP_RUNTIME_CHECKS
        if(rows_!=other.rows_||columns_!=other.columns_)throw std::invalid_argument("Matrix: shape mismatch");
#endif
        for(size_type i=0;i<values_.size();++i)values_[i]+=other.values_[i];
        return *this;
    }
    Matrix& operator-=(const Matrix& other) {
#ifndef SKIP_RUNTIME_CHECKS
        if(rows_!=other.rows_||columns_!=other.columns_)throw std::invalid_argument("Matrix: shape mismatch");
#endif
        for(size_type i=0;i<values_.size();++i)values_[i]-=other.values_[i];
        return *this;
    }
    Matrix& operator*=(const Matrix& other);
    friend Matrix operator+(Matrix a,const Matrix& b){a+=b;return a;}
    friend Matrix operator-(Matrix a,const Matrix& b){a-=b;return a;}
    bool operator==(const Matrix&)const=default;
};
#endif
#ifndef SIRKIT_MATRIX_ARITHMETIC_DEFINED
#define SIRKIT_MATRIX_ARITHMETIC_DEFINED
template<class T>
Matrix<T> operator*(const Matrix<T>& a,const Matrix<T>& b) {
#ifndef SKIP_RUNTIME_CHECKS
    if(a.cols()!=b.rows())throw std::invalid_argument("Matrix product: shape mismatch");
#endif
    Matrix<T> result(a.rows(),b.cols());
    if(result.empty()||a.cols()==0)return result;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))
    if constexpr(std::is_same_v<T,std::uint32_t>) {
        if(b.cols()>=16&&a.size()>=64&&/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::matrix_u32_avx2_available()) {
            // 小さい右行列と短い内積は従来の全内積累積を維持する。
            if(a.cols()>64 && b.size()>262144)
                /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::matrix_u32_tiled_avx2(a.values().data(),b.values().data(),result.values().data(),a.rows(),a.cols(),b.cols());
            else
            /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::matrix_u32_accumulate_avx2(a.values().data(),b.values().data(),result.values().data(),a.rows(),a.cols(),b.cols());
            return result;
        }
    }
#endif

    for(std::size_t i=0;i<a.rows();++i) {
        auto destination=result.row(i);const auto left=a.row(i);
        for(std::size_t k=0;k<a.cols();++k) {
            const T multiplier=left[k];const auto right=b.row(k);
            for(std::size_t j=0;j<b.cols();++j)destination[j]+=multiplier*right[j];
        }
    }
    return result;
}

template<std::uint32_t Mod>
Matrix<std::uint32_t> MatrixProductMod(const Matrix<std::uint32_t> &a, const Matrix<std::uint32_t> &b)
{
    static_assert(Mod > 0);
#ifndef SKIP_RUNTIME_CHECKS
    if (a.cols() != b.rows())
    {
        throw std::invalid_argument("MatrixProductMod: shape mismatch");
    }
    if (std::any_of(a.values().begin(), a.values().end(), [](auto x) { return x >= Mod; })
        || std::any_of(b.values().begin(), b.values().end(), [](auto x) { return x >= Mod; }))
    {
        throw std::invalid_argument("MatrixProductMod: noncanonical coefficient");
    }
#endif
    Matrix<std::uint32_t> result(a.rows(), b.cols());
    if (result.empty() || a.cols() == 0)
    {
        return result;
    }
    if constexpr (Mod > 1)
    {
        // 内積の区切りごとに、前の剰余を加える余裕を残す。
        constexpr std::uint64_t upper = Mod - 1;
        constexpr auto capacity = (std::numeric_limits<std::uint64_t>::max() - upper) / (upper * upper);
        constexpr auto terms = static_cast<std::size_t>(std::min<std::uint64_t>(capacity, 128));
        const auto rows = a.rows();
        const auto inner = a.cols();
        const auto columns = b.cols();
        std::size_t vector_end = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__GNUC__) && !defined(__clang__) && (defined(__x86_64__) || defined(__i386__))
        if constexpr (Mod <= (std::uint32_t{1} << 31))
        {
            if (rows > ::sirkit::detail::matrix_mod_strassen_leaf && rows == inner && inner == columns
                && std::has_single_bit(rows) && ::sirkit::detail::matrix_u32_avx2_available())
            {
                // 3(n/2)^2 + 3(n/4)^2 + … は n^2 未満。
                std::vector<std::uint32_t> work(result.size());
                ::sirkit::detail::matrix_mod_strassen_avx2<Mod, terms>(
                    a.values().data(), inner, b.values().data(), columns, result.values().data(),
                    columns, rows, work.data());
                return result;
            }
        }
        if (columns >= 8 && inner >= 8 && ::sirkit::detail::matrix_u32_avx2_available())
        {
            vector_end = columns - columns % 8;
            constexpr std::size_t panel = 512;
            const auto *left = a.values().data();
            const auto *right = b.values().data();
            auto *destination = result.values().data();
            for (std::size_t k = 0; k < inner;)
            {
                const auto count = std::min(panel, inner - k);
                for (std::size_t j = 0; j < vector_end; j += 8)
                {
                    std::array<std::uint32_t, panel * 8> packed;
                    for (std::size_t t = 0; t < count; ++t)
                    {
                        std::copy_n(right + (k + t) * columns + j, 8, packed.data() + t * 8);
                    }
                    std::size_t i = 0;
                    for (; rows - i >= 2; i += 2)
                    {
                        ::sirkit::detail::matrix_mod_block_avx2<Mod, terms, 2>(
                            left + i * inner + k, packed.data(),
                            destination + i * columns + j, inner, columns, count);
                    }
                    for (; i < rows; ++i)
                    {
                        ::sirkit::detail::matrix_mod_block_avx2<Mod, terms, 1>(
                            left + i * inner + k, packed.data(),
                            destination + i * columns + j, inner, columns, count);
                    }
                }
                k += count;
            }
        }
#endif
        constexpr std::size_t tile = 32;
        for (std::size_t i = 0; i < rows; ++i)
        {
            const auto left = a.row(i);
            auto destination = result.row(i);
            for (std::size_t j = vector_end; j < columns;)
            {
                const auto width = std::min(tile, columns - j);
                for (std::size_t k = 0; k < inner;)
                {
                    const auto end = k + std::min(terms, inner - k);
                    std::array<std::uint64_t, tile> sum{};
                    for (; k < end; ++k)
                    {
                        const auto right = b.row(k).subspan(j, width);
                        const auto coefficient = static_cast<std::uint64_t>(left[k]);
                        for (std::size_t column = 0; column < width; ++column)
                        {
                            sum[column] += coefficient * right[column];
                        }
                    }
                    for (std::size_t column = 0; column < width; ++column)
                    {
                        destination[j + column] = (sum[column] + destination[j + column]) % Mod;
                    }
                }
                j += width;
            }
        }
    }
    return result;
}
template<class T>Matrix<T>& Matrix<T>::operator*=(const Matrix& other) {
    auto result=*this*other;swap(result);return *this;
}
template<class T>Matrix<T> MatrixIdentity(std::size_t n) {
    Matrix<T> result(n,n);for(std::size_t i=0;i<n;++i)result.row(i)[i]=T{1};return result;
}
template<class T>Matrix<T> MatrixPower(Matrix<T> base,std::uint64_t exponent) {
#ifndef SKIP_RUNTIME_CHECKS
    if(base.rows()!=base.cols())throw std::invalid_argument("MatrixPower: non-square");
#endif
    auto result=MatrixIdentity<T>(base.rows());
    while(exponent){if(exponent&1)result*=base;exponent>>=1;if(exponent)base*=base;}
    return result;
}
template<class T>std::vector<T> MatrixApply(const Matrix<T>& matrix,const std::vector<T>& vector) {
#ifndef SKIP_RUNTIME_CHECKS
    if(matrix.cols()!=vector.size())throw std::invalid_argument("MatrixApply: shape mismatch");
#endif
    std::vector<T> result(matrix.rows(),T{0});
    for(std::size_t i=0;i<matrix.rows();++i){const auto row=matrix.row(i);for(std::size_t j=0;j<matrix.cols();++j)result[i]+=row[j]*vector[j];}
    return result;
}
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <optional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <immintrin.h>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#endif
#ifndef SIRKIT_MATRIX_POWER_MOD_DEFINED
#define SIRKIT_MATRIX_POWER_MOD_DEFINED

namespace detail
{
#if defined(__GNUC__) && !defined(__clang__) && defined(__OPTIMIZE__) && !defined(__OPTIMIZE_SIZE__)
// 固定長の内積ループの展開は、この分解に限定する。
#pragma GCC push_options
#pragma GCC optimize("O3")
#endif
template <std::uint32_t Mod>
class ModularKrylovBasis
{
    using Value = std::uint32_t;
    using Wide = std::uint64_t;
    using Index = std::size_t;
    using Mat = Matrix<Value>;
    using Row = std::vector<Value>;
    static_assert(Mod >= 2 && Mod <= (1U << 30));
    const Mat &matrix_;
    const Index size_;
    // ベクトルに作用させるとき、一次従属となるまでに現れた行だけを初期化する。
    struct Workspace
    {
        Index width;
        Row values;
        explicit Workspace(Index n) : width(n)
        {
            // n × n の入力行列が存在するので、要素数は Row の最大長以内。
            values.reserve(n * n);
        }
        std::span<Value> row(Index i)
        {
            return {values.data() + i * width, width};
        }
        Value operator()(Index i, Index j) const
        {
            return values[i * width + j];
        }
        std::span<Value> Append()
        {
            const auto start = values.size();
            values.resize(start + width);
            return {values.data() + start, width};
        }
    };
    Workspace basis_, lower_, echelon_;
    Row inverse_;
    std::vector<Index> pivots_;
    struct Block
    {
        Index offset = 0;
        Row relation;
    };
    std::vector<Block> blocks_;
    Wide seed_;
    static Value Multiply(Value x, Value y)
    {
        return static_cast<Value>(static_cast<Wide>(x) * y % Mod);
    }
    static Value ScalarPower(Value x, Wide k)
    {
        Value y = 1;
        for (; k; k >>= 1, x = Multiply(x, x))
        {
            if (k & 1)
            {
                y = Multiply(x, y);
            }
        }
        return y;
    }
    // 16 回の加算ごとに各成分の上位 32 ビットを畳む。
    struct Accumulator
    {
        static constexpr Wide kRadix = (Wide{1} << 32) % Mod;
        static constexpr Wide kBound = std::numeric_limits<Value>::max() * (kRadix + 1);
        static constexpr Wide kProduct = Wide{Mod - 1} * (Mod - 1);
        static constexpr int kBatch = 16;
        static_assert(kProduct <= (std::numeric_limits<Wide>::max() - kBound) / kBatch);

        std::vector<Wide> d;
        int count = 0;
        explicit Accumulator(Index n) : d(n)
        {
        }
        void Clear()
        {
            std::fill(d.begin(), d.end(), 0);
            count = 0;
        }
        void Fold()
        {
            if (++count == kBatch)
            {
                Index j = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
                const auto low = _mm256_set1_epi64x(0xffffffff);
                const auto scale = _mm256_set1_epi32(static_cast<int>(kRadix));
                for (; j + 4 <= d.size(); j += 4)
                {
                    auto *ptr = reinterpret_cast<__m256i *>(d.data() + j);
                    const auto x = _mm256_loadu_si256(ptr);
                    const auto high = _mm256_mul_epu32(_mm256_srli_epi64(x, 32), scale);
                    _mm256_storeu_si256(ptr, _mm256_add_epi64(_mm256_and_si256(x, low), high));
                }
#else
                for (; j + 8 <= d.size(); j += 8)
                {
                    for (Index k = 0; k < 8; ++k)
                    {
                        auto &x = d[j + k];
                        x = (x >> 32) * kRadix + static_cast<Value>(x);
                    }
                }
#endif
                for (; j < d.size(); ++j)
                {
                    auto &x = d[j];
                    x = (x >> 32) * kRadix + static_cast<Value>(x);
                }
                count = 0;
            }
        }
        void Add(Value t, const Value *data, Index l, Index r)
        {
            AddAt(l, t, data + l, r - l);
        }
        void Add(Value t, const Value *data)
        {
            if (t)
            {
                AddAt(0, t, data, d.size());
            }
        }
        void AddAt(Index pos, Value t, const Value *a, Index n)
        {
            auto *dst = d.data() + pos;
            Index j = 0;
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            const auto factor = _mm256_set1_epi32(static_cast<int>(t));
            for (; j + 4 <= n; j += 4)
            {
                const auto part = _mm_loadu_si128(reinterpret_cast<const __m128i *>(a + j));
                const auto product = _mm256_mul_epu32(_mm256_cvtepu32_epi64(part), factor);
                auto *ptr = reinterpret_cast<__m256i *>(dst + j);
                _mm256_storeu_si256(ptr, _mm256_add_epi64(_mm256_loadu_si256(ptr), product));
            }
#else
            for (; j + 8 <= n; j += 8)
            {
                for (Index k = 0; k < 8; ++k)
                {
                    dst[j + k] += static_cast<Wide>(t) * a[j + k];
                }
            }
#endif
            for (; j < n; ++j)
            {
                dst[j] += static_cast<Wide>(t) * a[j];
            }
            Fold();
        }
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
        // 行全体を足すときだけ、8 列ずつ偶数列と奇数列に分ける。
        // 端数は元の並びのまま扱い、最後に Unpack で元に戻す。
        template <Index Terms>
        void AddRows(const Value *terms, const Value *const *rows)
        {
            __m256i scales[Terms];
            for (Index k = 0; k < Terms; ++k)
            {
                scales[k] = _mm256_set1_epi32(static_cast<int>(terms[k]));
            }
            Index j = 0;
            for (; j + 8 <= d.size(); j += 8)
            {
                auto *ptr = reinterpret_cast<__m256i *>(d.data() + j);
                auto left = _mm256_loadu_si256(ptr);
                auto right = _mm256_loadu_si256(ptr + 1);
                for (Index k = 0; k < Terms; ++k)
                {
                    const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(rows[k] + j));
                    left = _mm256_add_epi64(left, _mm256_mul_epu32(x, scales[k]));
                    right = _mm256_add_epi64(right, _mm256_mul_epu32(_mm256_srli_epi64(x, 32), scales[k]));
                }
                _mm256_storeu_si256(ptr, left);
                _mm256_storeu_si256(ptr + 1, right);
            }
            for (; j < d.size(); ++j)
            {
                for (Index k = 0; k < Terms; ++k)
                {
                    d[j] += Wide{terms[k]} * rows[k][j];
                }
            }
            count += static_cast<int>(Terms) - 1;
            Fold();
        }

        template <class Weight, class Fetch>
        void Linear(Index start, Index end, Weight scale, Fetch fetch)
        {
            // 前の呼び出しで端数が残っていれば、先に 4 項の境界まで進める。
            constexpr Index width = 4;
            static_assert(kBatch % width == 0);
            const auto one = [&](Index i)
            {
                if (const auto t = scale(i))
                {
                    const auto *row = fetch(i);
                    AddRows<1>(&t, &row);
                }
            };
            auto i = start;
            for (; i < end && count % width; ++i)
            {
                one(i);
            }
            for (; i + width <= end; i += width)
            {
                Value terms[width];
                Value present = 0;
                for (Index k = 0; k < width; ++k)
                {
                    terms[k] = scale(i + k);
                    present |= terms[k];
                }
                if (present)
                {
                    const Value *rows[width];
                    for (Index k = 0; k < width; ++k)
                    {
                        rows[k] = fetch(i + k);
                    }
                    AddRows<width>(terms, rows);
                }
            }
            for (; i < end; ++i)
            {
                one(i);
            }
        }
#endif
        void Unpack()
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            for (Index i = 0; i + 8 <= d.size(); i += 8)
            {
                auto *ptr = reinterpret_cast<__m256i *>(d.data() + i);
                const auto x = _mm256_loadu_si256(ptr);
                const auto y = _mm256_loadu_si256(ptr + 1);
                const auto first = _mm256_unpacklo_epi64(x, y);
                const auto last = _mm256_unpackhi_epi64(x, y);
                _mm256_storeu_si256(ptr, _mm256_permute2x128_si256(first, last, 0x20));
                _mm256_storeu_si256(ptr + 1, _mm256_permute2x128_si256(first, last, 0x31));
            }
#endif
        }

        // Clear 直後に使う。通常版は 2 行ずつ足し、最後に端数を足す。
        void Combine(const Value *v, const Value *a, Index len)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            Linear(0, len, [&](Index i) { return v[i]; }, [&](Index i) { return a + i * d.size(); });
#else
            const auto n = d.size();
            Index i = 0;
            for (; i + 2 <= len; i += 2)
            {
                if ((v[i] | v[i + 1]) == 0)
                {
                    continue;
                }
                const auto *b = a + n * i;
                const Wide x = v[i], y = v[i + 1];
                Index j = 0;
                for (; j + 8 <= n; j += 8)
                {
                    for (Index k = 0; k < 8; ++k)
                    {
                        d[j + k] += x * b[j + k];
                    }
                    for (Index k = 0; k < 8; ++k)
                    {
                        d[j + k] += y * b[n + j + k];
                    }
                }
                for (; j < n; ++j)
                {
                    d[j] += x * b[j] + y * b[n + j];
                }
                count += 1;
                Fold();
            }
            for (; i < len; ++i)
            {
                Add(v[i], a + n * i);
            }
#endif
        }

        template <class Weight, class Fetch>
        void Subtract(Index start, Index end, Weight scale, Fetch fetch)
        {
#if !defined(SIRKIT_DISABLE_SIMD) && defined(__AVX2__)
            Linear(start, end, [&](Index i)
                   {
                       const auto t = scale(i);
                       return t ? Mod - t : 0;
                   }, fetch);
#else
            for (auto i = start; i < end; ++i)
            {
                if (const auto t = scale(i))
                {
                    Add(Mod - t, fetch(i));
                }
            }
#endif
        }
        void Store(Value *dst, Value t = 1) const
        {
            for (Index i = 0; i < d.size(); ++i)
            {
                dst[i] = (d[i] % Mod) * t % Mod;
            }
        }
    };
    void Advance(Value *v, Accumulator &tmp) const
    {
        tmp.Clear();
        tmp.Combine(v, matrix_.values().data(), size_);
        tmp.Unpack();
        tmp.Store(v);
    }
    // すでに選んだピボット列を 0 にする。残りに非零成分があれば既存の行から独立。
    void Start(Value *v)
    {
        for (Index j = 0; j < size_; ++j)
        {
            seed_ ^= seed_ << 13;
            seed_ ^= seed_ >> 7;
            seed_ ^= seed_ << 17;
            v[j] = static_cast<Value>(seed_ % Mod);
        }
        for (auto i : pivots_)
        {
            v[i] = 0;
        }
        for (Index j = 0; j < size_; ++j)
        {
            if (v[j])
            {
                return;
            }
        }
        std::fill_n(v, size_, 1);
        for (auto i : pivots_)
        {
            v[i] = 0;
        }
    }
    // 基底 K を下三角行列 L と階段行列 E の積で持つ。従属なら v = coords E として返す。
    bool Append(Index size, const Value *v, Value *coords, Accumulator &tmp)
    {
        tmp.Clear();
        for (Index j = 0; j < size_; ++j)
        {
            tmp.d[j] = v[j];
        }
        for (Index i = 0; i < size; ++i)
        {
            auto pivot = pivots_[i];
            Value x = tmp.d[pivot] % Mod;
            coords[i] = x;
            if (x)
            {
                tmp.Add(Mod - x, echelon_.row(i).data(), pivot + 1, size_);
            }
            tmp.d[pivot] = 0;
        }
        if (size == size_)
        {
            return false;
        }
        for (Index j = 0; j < size_; ++j)
        {
            Value c = tmp.d[j] % Mod;
            if (!c)
            {
                continue;
            }
            auto row = echelon_.Append();
            coords[size] = c;
            inverse_[size] = ScalarPower(c, Mod - 2);
            pivots_.push_back(j);
            for (; j < size_; ++j)
            {
                row[j] = (tmp.d[j] % Mod) * inverse_[size] % Mod;
            }
            std::copy_n(coords, size + 1, lower_.Append().begin());
            basis_.values.insert(basis_.values.end(), v, v + size_);
            return true;
        }
        return false;
    }
    // coords E を coeff K に変換し、今回の系列だけで閉じるように最初の行を補正する。
    bool Split(Index start, Index end, Row &coeff)
    {
        Accumulator tmp(size_);
        for (Index i = 0; i < end; ++i)
        {
            tmp.d[i] = coeff[i];
        }
        for (Index i = end; i-- != 0;)
        {
            Value t = coeff[i] = Multiply(tmp.d[i] % Mod, inverse_[i]);
            if (t)
            {
                tmp.Add(Mod - t, lower_.row(i).data(), 0, i);
            }
        }
        Row c(coeff.begin() + start, coeff.begin() + end);
        Index len = end - start;
        std::vector<std::pair<Index, Value>> offsets;
        // 以前の系列の成分を p(x) = x^len - Σ c[i]x^i で割る。余りがあればこの分解は使わない。
        for (const auto &block : blocks_)
        {
            const auto l = block.offset, r = l + block.relation.size();
            for (Index j = r; j > l + len;)
            {
                --j;
                Value f = coeff[j];
                if (!f)
                {
                    continue;
                }
                for (Index i = 0; i < len; ++i)
                {
                    coeff[j - len + i] = (coeff[j - len + i] + static_cast<Wide>(f) * c[i]) % Mod;
                }
            }
            for (Index j = l; j < std::min(r, l + len); ++j)
            {
                if (coeff[j])
                {
                    return false;
                }
            }
            for (Index j = l + len; j < r; ++j)
            {
                if (coeff[j])
                {
                    offsets.emplace_back(j - len, Mod - coeff[j]);
                }
            }
        }
        // 商の次数は以前の系列の長さから len を引いた数より小さい。基底の範囲を出ずに引ける。
        if (!offsets.empty())
        {
            for (Index i = 0; i < len; ++i)
            {
                for (auto m : {&basis_, &lower_})
                {
                    auto dest = m->row(start + i);
                    tmp.Clear();
                    for (Index j = 0; j < size_; ++j)
                    {
                        tmp.d[j] = dest[j];
                    }
                    for (auto [l, weight] : offsets)
                    {
                        tmp.Add(weight, m->row(l + i).data(), 0, m == &basis_ ? size_ : l + i + 1);
                    }
                    tmp.Store(dest.data());
                }
            }
        }
        blocks_.push_back(Block{start, std::move(c)});
        return true;
    }
    // p で割った余りを保ちながら x を掛ける。
    static void Shift(const Row &c, Row &x)
    {
        Index d = c.size();
        Value last = x[d - 1];
        for (Index i = d - 1; i; --i)
        {
            x[i] = (x[i - 1] + static_cast<Wide>(last) * c[i]) % Mod;
        }
        x[0] = Multiply(c[0], last);
    }
    // 指数の上位から x^k mod p を作る。二乗では対角以外の積をまとめて 2 倍する。
    static Row Power(const Row &c, Wide k)
    {
        Index d = c.size();
        if (d == 1)
        {
            return Row{ScalarPower(c[0], k)};
        }
        Row x(d);
        Index prefix = 0;
        auto i = std::bit_width(k);
        while (i > 0 && 2 * prefix + ((k >> (i - 1)) & 1) < d)
        {
            --i;
            prefix = 2 * prefix + ((k >> i) & 1);
        }
        x[prefix] = 1;
        Accumulator poly(d + d);
        while (i-- > 0)
        {
            poly.Clear();
            for (Index j = 0; j < d; ++j)
            {
                if (!x[j])
                {
                    continue;
                }
                Value f = x[j] + x[j];
                if (f >= Mod)
                {
                    f -= Mod;
                }
                poly.d[2 * j] += static_cast<Wide>(x[j]) * x[j];
                poly.AddAt(j, f, x.data(), j);
            }
            for (Index j = 2 * d - 1; j-- > d;)
            {
                Value f = poly.d[j] % Mod;
                if (!f)
                {
                    continue;
                }
                poly.AddAt(j - d, f, c.data(), d);
            }
            for (Index j = 0; j < d; ++j)
            {
                x[j] = poly.d[j] % Mod;
            }
            if ((k >> i) & 1)
            {
                Shift(c, x);
            }
        }
        return x;
    }
    // K A = C K より L E A^k = C^k K。右辺を 1 行ずつ作り、前進代入と後退代入で解く。
    Mat Solve(Wide k)
    {
        Mat res(size_, size_);
        const auto fetch = [&](Index j) { return res.row(pivots_[j]).data(); };
        Accumulator tmp(size_);
        for (const auto &block : blocks_)
        {
            auto s = block.offset;
            const auto &c = block.relation;
            Row z = Power(c, k);
            for (Index i = s; i < s + c.size(); ++i)
            {
                tmp.Clear();
                tmp.Combine(z.data(), basis_.row(s).data(), c.size());
                tmp.Subtract(0, i, [&](Index j) { return lower_(i, j); }, fetch);
                tmp.Unpack();
                tmp.Store(res.row(pivots_[i]).data(), inverse_[i]);
                if (i + 1 < s + c.size())
                {
                    Shift(c, z);
                }
            }
        }
        for (Index i = size_; i-- > 0;)
        {
            tmp.Clear();
            auto row = res.row(pivots_[i]);
            tmp.Subtract(i + 1, size_, [&](Index j) { return echelon_(i, pivots_[j]); }, fetch);
            tmp.Unpack();
            for (Index j = 0; j < size_; ++j)
            {
                row[j] = static_cast<Value>((tmp.d[j] + row[j]) % Mod);
            }
        }
        return res;
    }

public:
    ModularKrylovBasis(const Mat &m, Wide sd)
        : matrix_(m), size_(m.rows()), basis_(size_), lower_(size_), echelon_(size_),
          inverse_(size_), seed_(sd)
    {
    }
    std::optional<Mat> Decompose(Wide k)
    {
        Row v(size_), coords(size_);
        Accumulator tmp(size_);
        for (Index cur = 0; cur < size_;)
        {
            Index start = cur;
            Start(v.data());
            while (Append(cur, v.data(), coords.data(), tmp))
            {
                ++cur;
                Advance(v.data(), tmp);
            }
            if (!Split(start, cur, coords))
            {
                return std::nullopt;
            }
        }
        return Solve(k);
    }

    // 転置行列で v, v A^T, ... の 1 系列だけを作る。以前の系列がないので分解は必ず成功する。
    Row Apply(Wide k, Row v)
    {
        Accumulator tmp(size_);
        Row coords(size_);
        Index d = 0;
        while (Append(d, v.data(), coords.data(), tmp))
        {
            ++d;
            Advance(v.data(), tmp);
            if (d == k)
            {
                return v;
            }
        }
        if (!d)
        {
            return v;
        }
        Split(0, d, coords);
        const Row z = Power(blocks_.front().relation, k);
        tmp.Clear();
        tmp.Combine(z.data(), basis_.values.data(), d);
        tmp.Unpack();
        tmp.Store(v.data());
        return v;
    }
};
#if defined(__GNUC__) && !defined(__clang__) && defined(__OPTIMIZE__) && !defined(__OPTIMIZE_SIZE__)
#pragma GCC pop_options
#endif
template <std::uint32_t Mod>
struct ModularMatrixPower
{
    using Value = std::uint32_t;
    using Wide = std::uint64_t;
    using Index = std::size_t;
    using Mat = Matrix<Value>;
    using Row = std::vector<Value>;
    static_assert(Mod > 0);
    static consteval bool SmallPrime()
    {
        if (Mod < 2 || Mod > (1U << 30))
        {
            return false;
        }
        if (Mod % 2 == 0)
        {
            return Mod == 2;
        }
        for (Value i = 3; i <= Mod / i; i += 2)
        {
            if (Mod % i == 0)
            {
                return false;
            }
        }
        return true;
    }
    static void Validate([[maybe_unused]] const Mat &a)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (a.cols() != a.rows())
        {
            throw std::invalid_argument("MatrixPowerMod: not square");
        }
        if (std::any_of(a.values().begin(), a.values().end(),
                        [](Value x)
                        {
                            return x >= Mod;
                        }))
        {
            throw std::invalid_argument("MatrixPowerMod: noncanonical coefficient");
        }
#endif
    }
    static Mat Binary(const Mat &a, Wide k)
    {
        auto result = a;
        for (auto i = std::bit_width(k) - 1; i-- > 0;)
        {
            result = MatrixProductMod<Mod>(result, result);
            if ((k >> i) & 1)
            {
                result = MatrixProductMod<Mod>(result, a);
            }
        }
        return result;
    }
    struct Arc
    {
        Index to = 0;
        Value weight = 0;
        void Follow(Arc step)
        {
            to = step.to;
            weight = static_cast<Wide>(weight) * step.weight % Mod;
        }
    };
    // 各行に高々 1 個の非零成分しかない場合、積は行き先の合成と重みの積になる。
    static std::vector<Arc> Paths(const Mat &a, Wide k)
    {
        const auto n = a.rows();
        std::vector<Arc> step(n);
        for (Index i = 0; i < n; ++i)
        {
            auto row = a.row(i);
            for (Index j = 0; j < n; ++j)
            {
                if (!row[j])
                {
                    continue;
                }
                if (step[i].weight)
                {
                    return {};
                }
                step[i] = {j, row[j]};
            }
        }
        auto result = step;
        std::vector<Arc> squared(n);
        for (auto i = std::bit_width(k) - 1; i-- > 0;)
        {
            for (Index j = 0; j < n; ++j)
            {
                auto &edge = squared[j];
                edge = result[j];
                edge.Follow(result[edge.to]);
                if ((k >> i) & 1)
                {
                    edge.Follow(step[edge.to]);
                }
            }
            result.swap(squared);
        }
        return result;
    }
    static Mat Power(const Mat &a, Wide k)
    {
        Validate(a);
        const auto n = a.rows();
        if (k == 1 || !n || Mod == 1)
        {
            return a;
        }
        if (k == 0)
        {
            return MatrixIdentity<Value>(n);
        }
        if (auto moves = Paths(a, k); !moves.empty())
        {
            Mat ans(n, n);
            for (Index i = 0; i < n; ++i)
            {
                ans(i, moves[i].to) = moves[i].weight;
            }
            return ans;
        }
        if constexpr (SmallPrime())
        {
            // 少ない積で済む指数なら二分累乗を使う。分解に失敗した場合も必ず二分累乗に戻れる。
            if (std::bit_width(k) + std::popcount(k) > 7)
            {
                if (auto result = ModularKrylovBasis<Mod>(a, 0xb163d935ecULL).Decompose(k))
                {
                    return std::move(*result);
                }
                const auto transpose = a.transposed();
                if (auto result = ModularKrylovBasis<Mod>(transpose, 0x510e527fade682d1ULL).Decompose(k))
                {
                    return result->transposed();
                }
                // 両方向の出発点が別々の不変部分空間に捕まる場合もある。係数で初期値を変え、最後の一度だけ試す。
                Wide retry = 0xfa196a3c7dULL;
                for (auto x : a.values())
                {
                    retry = std::rotl(retry + x, 17) * 0x9e3779b97f4a7c15ULL;
                }
                if (auto result = ModularKrylovBasis<Mod>(a, retry).Decompose(k))
                {
                    return std::move(*result);
                }
            }
        }
        return Binary(a, k);
    }
    static Row Apply(const Mat &a, Wide k, std::span<const Value> v)
    {
        Validate(a);
        const auto n = a.rows();
#ifndef SKIP_RUNTIME_CHECKS
        if (n != v.size())
        {
            throw std::invalid_argument("MatrixPowerApplyMod: size mismatch");
        }
        if (std::any_of(v.begin(), v.end(),
                        [](Value x)
                        {
                            return x >= Mod;
                        }))
        {
            throw std::invalid_argument("MatrixPowerApplyMod: noncanonical coefficient");
        }
#endif
        Row result(v.begin(), v.end());
        if (k == 0 || !n || Mod == 1)
        {
            return result;
        }
        if (auto moves = Paths(a, k); !moves.empty())
        {
            for (Index i = 0; i < n; ++i)
            {
                result[i] = static_cast<Wide>(v[moves[i].to]) * moves[i].weight % Mod;
            }
            return result;
        }
        if constexpr (SmallPrime())
        {
            const auto transpose = a.transposed();
            return ModularKrylovBasis<Mod>(transpose, 0).Apply(k, std::move(result));
        }
        else
        {
            // A^(2^i) を二乗で更新し、i ビット目が 1 のときだけ列ベクトルに作用させる。
            // 前の剰余と次の terms 項を足しても 64 ビットに収まる。
            constexpr Index terms = Mod <= (1U << 30) ? 16 : Mod <= (1U << 31) ? 4 : 1;
            constexpr Wide bound = Mod - 1;
            static_assert(bound * bound <= (std::numeric_limits<Wide>::max() - bound) / terms);
            Row scratch(n);
            auto square = a;
            while (true)
            {
                if (k & 1)
                {
                    for (Index i = 0; i < n; ++i)
                    {
                        Wide sum = 0;
                        const auto row = square.row(i);
                        Index j = 0;
                        for (; j + terms <= n; j += terms)
                        {
                            for (Index l = 0; l < terms; ++l)
                            {
                                sum += static_cast<Wide>(row[j + l]) * result[j + l];
                            }
                            sum %= Mod;
                        }
                        for (; j < n; ++j)
                        {
                            sum += static_cast<Wide>(row[j]) * result[j];
                        }
                        scratch[i] = static_cast<Value>(sum % Mod);
                    }
                    result.swap(scratch);
                }
                k >>= 1;
                if (!k)
                {
                    return result;
                }
                square = MatrixProductMod<Mod>(square, square);
            }
        }
    }
};
} // namespace detail

template <std::uint32_t Mod = 998244353>
Matrix<std::uint32_t> MatrixPowerMod(const Matrix<std::uint32_t> &a, std::uint64_t k)
{
    return detail::ModularMatrixPower<Mod>::Power(a, k);
}

template <std::uint32_t Mod = 998244353>
std::vector<std::uint32_t> MatrixPowerApplyMod(const Matrix<std::uint32_t> &a, std::uint64_t k,
                                               std::span<const std::uint32_t> v)
{
    return detail::ModularMatrixPower<Mod>::Apply(a, k, v);
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_block_input.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_BLOCK_INPUT_DEFINED

// Reads whitespace-delimited unsigned 32-bit decimal fields, up to ten digits each.
class VerifyUnsignedBlockInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::FILE *file_;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, file_);
        position_ = 0;
        end_ = remaining + read;
        eof_ = read < block - remaining;
        std::fill_n(buffer_.data() + end_, lookahead, 0);
    }

    static std::uint32_t parse(const unsigned char *&cursor)
    {
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, cursor, sizeof(word));
            constexpr std::uint64_t zero = 0x3030303030303030ULL;
            constexpr std::uint64_t bias = 0x4646464646464646ULL;
            constexpr std::uint64_t high = 0x8080808080808080ULL;
            // 連続する8桁を、2桁・4桁のまとまりに順に変換する。
            if ((((word - zero) | (word + bias)) & high) == 0)
            {
                const auto digits = word & 0x0f0f0f0f0f0f0f0fULL;
                const auto pairs = (digits * 10 + (digits >> 8)) & 0x00ff00ff00ff00ffULL;
                const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
                value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
                cursor += 8;
            }
        }
        while (static_cast<unsigned>(*cursor - '0') < 10)
        {
            value = value * 10 + (*cursor - '0');
            ++cursor;
        }
        return value;
    }

public:
    explicit VerifyUnsignedBlockInput(std::FILE *file = stdin) : file_(file) {}

    bool read(std::span<std::uint32_t> values)
    {
        auto *out = values.data();
        std::size_t written = 0;
        while (written < values.size())
        {
            if (!eof_ && end_ - position_ < lookahead)
            {
                refill();
            }
            const auto *cursor = buffer_.data() + position_;
            const auto *end = buffer_.data() + (eof_ ? end_ : end_ - lookahead + 1);
            while (cursor < end && written < values.size())
            {
                if (*cursor <= ' ')
                {
                    ++cursor;
                    continue;
                }
                const auto *start = cursor;
                out[written] = parse(cursor);
                if (cursor == start)
                {
                    return false;
                }
                ++written;
                if (cursor < buffer_.data() + end_)
                {
                    ++cursor;
                }
            }
            position_ = static_cast<std::size_t>(cursor - buffer_.data());
            if (eof_ && position_ == end_)
            {
                break;
            }
        }
        return written == values.size();
    }
};
#endif

// Verify support: Verify/current/common/unsigned_decimal_output.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_OUTPUT_DEFINED

#include <charconv>
#include <cstdint>
#include <cstring>

// out から20バイト以上書けること。末尾の次の位置を返す。
inline char *verify_write_unsigned(char *out, std::uint64_t value)
{
    struct Digits
    {
        char table[10000][4];
        constexpr Digits()
        {
            for (unsigned i = 0; i < 10000; ++i)
            {
                unsigned x = i;
                for (int j = 3; j >= 0; --j)
                {
                    table[i][j] = static_cast<char>('0' + x % 10);
                    x /= 10;
                }
            }
        }
    };
    static constexpr Digits digits;
    // 9〜16桁では下8桁を一度に分離し、4桁ずつ転記する。
    if (value >= 100'000'000 && value < 10'000'000'000'000'000ULL)
    {
        const unsigned high = value / 100'000'000;
        const unsigned low = value % 100'000'000;
        if (high >= 10000)
        {
            out = std::to_chars(out, out + 4, high / 10000).ptr;
            std::memcpy(out, digits.table[high % 10000], 4);
            out += 4;
        }
        else out = std::to_chars(out, out + 4, high).ptr;
        std::memcpy(out, digits.table[low / 10000], 4);
        std::memcpy(out + 4, digits.table[low % 10000], 4);
        return out + 8;
    }
    return std::to_chars(out, out + 20, value).ptr;

}
#endif


#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>

int main()
{
    std::size_t n{};
    std::uint64_t k{};
    if (std::scanf("%zu%" SCNu64, &n, &k) != 2)
    {
        return 0;
    }
    sirkit::Matrix<std::uint32_t> a(n, n);
    static VerifyUnsignedBlockInput input;
    if (!input.read(a.values()))
    {
        return 1;
    }
    const auto result = sirkit::MatrixPowerMod(a, k);
    // Each uint32_t and its delimiter need at most 11 bytes. The writer requires 20 bytes available.
    const auto row_space = 11 * n + 20;
    const auto capacity = std::max<std::size_t>(65536, row_space);
    auto data = std::make_unique_for_overwrite<char[]>(capacity);
    auto *const buffer = data.get();
    auto *out = buffer;
    auto flush = [&]()
    {
        const auto length = static_cast<std::size_t>(out - buffer);
        out = buffer;
        return std::fwrite(buffer, 1, length, stdout) == length;
    };
    for (std::size_t i = 0; i < n; ++i)
    {
        if (out > buffer + (capacity - row_space) && !flush())
        {
            return 1;
        }
        for (auto x : result.row(i))
        {
            out = verify_write_unsigned(out, x);
            *out++ = ' ';
        }
        out[-1] = '\n';
    }
    return !flush();
}
