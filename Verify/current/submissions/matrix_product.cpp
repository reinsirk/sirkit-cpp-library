#define SKIP_RUNTIME_CHECKS
// Verify: https://judge.yosupo.jp/problem/matrix_product
// Submission: https://judge.yosupo.jp/submission/422041

// Library: Math/Matrix.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（用途・Verify問題）: https://nyaannyaan.github.io/library/matrix/matrix.hpp
// 参考（大きい正方行列積）: V. Strassen, Gaussian elimination is not optimal, https://doi.org/10.1007/BF02165411
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/matrix.md
//
// API一覧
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
#include <array>
#include <bit>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

// 問題の入力は10桁未満の非負整数と空白からなる。
#ifdef SKIP_RUNTIME_CHECKS
namespace
{
class MatrixProductInput
{
    static constexpr std::size_t block = 128 * 1024;
    static constexpr std::size_t lookahead = 10;
    std::array<unsigned char, block + lookahead> buffer_;
    std::size_t position_ = 0;
    std::size_t end_ = 0;
    bool eof_ = false;

    void refill()
    {
        const auto remaining = end_ - position_;
        std::memmove(buffer_.data(), buffer_.data() + position_, remaining);
        const auto read = std::fread(buffer_.data() + remaining, 1, block - remaining, stdin);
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

inline constexpr auto matrix_decimal_chunks = []
{
    std::array<std::array<char, 4>, 10000> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
    {
        table[i] = {static_cast<char>('0' + i / 1000), static_cast<char>('0' + i / 100 % 10),
                    static_cast<char>('0' + i / 10 % 10), static_cast<char>('0' + i % 10)};
    }
    return table;
}();

void write_matrix(const Matrix<std::uint32_t> &values)
{
    if (values.empty())
    {
        return;
    }
    std::vector<char> line(values.cols() * 11);
    for (std::size_t i = 0; i < values.rows(); ++i)
    {
        auto *out = line.data();
        const auto row = values.row(i);
        for (std::size_t j = 0; j < row.size(); ++j)
        {
            const auto value = row[j];
            // 法は998244353なので、9桁の値は先頭1桁と4桁ずつに分けられる。
            if (value >= 100000000)
            {
                const auto upper = value / 10000;
                *out = static_cast<char>('0' + upper / 10000);
                std::memcpy(out + 1, matrix_decimal_chunks[upper % 10000].data(), 4);
                std::memcpy(out + 5, matrix_decimal_chunks[value % 10000].data(), 4);
                out += 9;
            }
            else
            {
                out = std::to_chars(out, line.data() + line.size(), value).ptr;
            }
            *out++ = j + 1 == row.size() ? '\n' : ' ';
        }
        std::fwrite(line.data(), 1, static_cast<std::size_t>(out - line.data()), stdout);
    }
}
}
#endif

int main()
{
#ifdef SKIP_RUNTIME_CHECKS
    MatrixProductInput input;
    const auto read = [&](std::span<std::uint32_t> values) { return input.read(values); };
#else
    const auto read = [](std::span<std::uint32_t> values)
    {
        for (auto &value : values)
        {
            if (!(verify_in >> value))
            {
                return false;
            }
        }
        return true;
    };
#endif
    std::array<std::uint32_t, 3> shape;
    if (!read(shape))
    {
        return 0;
    }
    const auto [n, m, k] = shape;
    Matrix<std::uint32_t> a(n, m), b(m, k);
    if (!read(a.values()) || !read(b.values()))
    {
        return 0;
    }
    const auto result = MatrixProductMod<998244353>(a, b);
#ifdef SKIP_RUNTIME_CHECKS
    write_matrix(result);
#else
    for (std::size_t i = 0; i < result.rows(); ++i)
    {
        const auto row = result.row(i);
        for (std::size_t j = 0; j < row.size(); ++j)
        {
            verify_out << row[j] << (j + 1 == row.size() ? '\n' : ' ');
        }
    }
#endif
}
