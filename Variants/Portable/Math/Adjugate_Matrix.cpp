// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Math/Adjugate_Matrix.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/adjugate_matrix.md
//
// API一覧
// MatrixAdjugate(matrix): 正方行列の余因子行列を転置した随伴行列を返す。特異行列にも対応。
// Matrix<T>の係数Tは正確な体。0×0は空行列、1×1は{1}。入力は変更しない。
// n行n列でO(1+n³)時間・O(n²)追加領域。Tの体演算・コピーは各O(1)と数える。
//
// [同梱の消去とMatrix]
// 以下の消去は正確な体Tが前提。Mint等は利用側が用意する。整数型・一般の合成数法・浮動小数点は対象外。
// GaussianElimination(a,reduced=false): 値で受け取った行列を行基本変形。元のlvalueは変更せず結果を返す。
// GaussianEliminationResult<T>: matrixはピボット1の階段形、pivot_columns/pivotsは列と正規化前の値、row_swapsは交換数。
// reduced=trueなら各ピボットの上も消去する。rank()はピボット数をO(1)で返す。
// rows=m,cols=nとし消去はO(m*n*min(m,n))時間・O(m*n)所有領域。0行・0列・矩形・特異も可。
// MatrixRank(a): 体上の階数。MatrixDeterminant(a): 正方行列の行列式、0x0はT{1}。消去と同計算量。
// MatrixInverse(a): 正方行列の逆行列をoptionalで返す。特異はnullopt、0x0は空の単位行列。O(n³)時間・O(n²)領域。
// SolveLinearSystem(a,b): a*x=bの一解と核の基底をoptionalで返す。不能ならnullopt、b.size()==a.rows()が前提。
// LinearSystemResult<T>: particularは長さnの一解、kernelは各行が核基底（列数n）、pivot_columnsはピボット列。
// SolveはO(m*(n+1)*(1+min(m,n))+n²)時間・O(m*(n+1)+n²)領域。0行では全空間、0列ではbが零のときだけ空の一解。
// 非零ピボットの逆数が1を作らなければdomain_error。これは係数型が体であること全体を検証するものではない。
// 0判定・非可逆ピボットの保護・内部容量上限はSKIP_RUNTIME_CHECKSでも維持する。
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
#include <cstddef>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <limits>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <optional>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <stdexcept>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <type_traits>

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
#ifndef SIRKIT_GAUSSIAN_RESULT_DEFINED
#define SIRKIT_GAUSSIAN_RESULT_DEFINED
template<class T>struct GaussianEliminationResult {
    Matrix<T> matrix;
    std::vector<std::size_t> pivot_columns;
    std::vector<T> pivots;
    std::size_t row_swaps=0;
    std::size_t rank()const noexcept{return pivot_columns.size();}
};
template<class T>struct LinearSystemResult {
    std::vector<T> particular;
    Matrix<T> kernel;
    std::vector<std::size_t> pivot_columns;
};
#endif
#ifndef SIRKIT_GAUSSIAN_DETAIL_DEFINED
#define SIRKIT_GAUSSIAN_DETAIL_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline std::size_t inverse_augmented_width(std::size_t n) {
    if (n > std::numeric_limits<std::size_t>::max() / 2)
        throw std::length_error("MatrixInverse: dimensions overflow");
    return n * 2;
}

template<class T>
GaussianEliminationResult<T> field_eliminate(Matrix<T> matrix,std::size_t pivot_end,bool reduced) {
    static_assert(!std::is_integral_v<T>,"Gaussian elimination requires an exact field type, not an integer type");
    GaussianEliminationResult<T> result{std::move(matrix),{},{},0};
    auto& work=result.matrix;
    result.pivot_columns.reserve(std::min(work.rows(),pivot_end));
    result.pivots.reserve(std::min(work.rows(),pivot_end));
    for(std::size_t column=0;column<pivot_end&&result.rank()<work.rows();++column) {
        const auto rank=result.rank();std::size_t candidate=rank;
        while(candidate<work.rows()&&work.row(candidate)[column]==T{0})++candidate;
        if(candidate==work.rows())continue;
        auto pivot_row=work.row(rank);
        if(candidate!=rank) {
            auto other=work.row(candidate);
            for(std::size_t j=column;j<work.cols();++j)std::swap(pivot_row[j],other[j]);
            ++result.row_swaps;
        }
        const T pivot=pivot_row[column];
        result.pivot_columns.push_back(column);result.pivots.push_back(pivot);
        if(pivot!=T{1}) {
            const T inverse=T{1}/pivot;
            if(pivot*inverse!=T{1})throw std::domain_error("Gaussian elimination: non-invertible pivot");
            for(std::size_t j=column+1;j<work.cols();++j)pivot_row[j]*=inverse;
            pivot_row[column]=T{1};
        }
        const auto begin=reduced?std::size_t{0}:rank+1;
        for(std::size_t i=begin;i<work.rows();++i) {
            if(i==rank)continue;
            auto destination=work.row(i);const T factor=destination[column];
            if(factor==T{0})continue;
            for(std::size_t j=column+1;j<work.cols();++j)destination[j]-=factor*pivot_row[j];
            destination[column]=T{0};
        }
    }
    return result;
}
}
#endif
#ifndef SIRKIT_FIELD_GAUSSIAN_DEFINED
#define SIRKIT_FIELD_GAUSSIAN_DEFINED
template<class T>GaussianEliminationResult<T> GaussianElimination(Matrix<T> matrix,bool reduced=false) {
    const auto columns=matrix.cols();
    return /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::field_eliminate(std::move(matrix),columns,reduced);
}
template<class T>std::size_t MatrixRank(const Matrix<T>& matrix) {
    return GaussianElimination(matrix).rank();
}
template<class T>T MatrixDeterminant(const Matrix<T>& matrix) {
#ifndef SKIP_RUNTIME_CHECKS
    if(matrix.rows()!=matrix.cols())throw std::invalid_argument("MatrixDeterminant: non-square");
#endif
    auto result=GaussianElimination(matrix);
    if(result.rank()!=matrix.rows())return T{0};
    T determinant{1};for(const auto& pivot:result.pivots)determinant*=pivot;
    return (result.row_swaps&1)?T{0}-determinant:determinant;
}
template<class T>std::optional<Matrix<T>> MatrixInverse(const Matrix<T>& matrix) {
#ifndef SKIP_RUNTIME_CHECKS
    if(matrix.rows()!=matrix.cols())throw std::invalid_argument("MatrixInverse: non-square");
#endif
    const auto n=matrix.rows();
    Matrix<T> augmented(n,/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::inverse_augmented_width(n));
    for(std::size_t i=0;i<n;++i){auto row=augmented.row(i);const auto source=matrix.row(i);std::copy(source.begin(),source.end(),row.begin());row[n+i]=T{1};}
    auto elimination=/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::field_eliminate(std::move(augmented),n,true);
    if(elimination.rank()!=n)return std::nullopt;
    Matrix<T> inverse(n,n);
    for(std::size_t i=0;i<n;++i){const auto row=elimination.matrix.row(i);std::copy(row.begin()+static_cast<std::ptrdiff_t>(n),row.end(),inverse.row(i).begin());}
    return inverse;
}
template<class T>
std::optional<LinearSystemResult<T>> SolveLinearSystem(const Matrix<T>& matrix,const std::vector<T>& rhs) {
#ifndef SKIP_RUNTIME_CHECKS
    if(matrix.rows()!=rhs.size())throw std::invalid_argument("SolveLinearSystem: rhs size mismatch");
#endif
    const auto m=matrix.rows(),n=matrix.cols();
    if(n==std::numeric_limits<std::size_t>::max())throw std::length_error("SolveLinearSystem: dimensions overflow");
    Matrix<T> augmented(m,n+1);
    for(std::size_t i=0;i<m;++i){auto row=augmented.row(i);const auto source=matrix.row(i);std::copy(source.begin(),source.end(),row.begin());row[n]=rhs[i];}
    auto elimination=/*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::field_eliminate(std::move(augmented),n,true);
    const auto rank=elimination.rank();
    for(std::size_t i=rank;i<m;++i)if(elimination.matrix.row(i)[n]!=T{0})return std::nullopt;
    LinearSystemResult<T> result{std::vector<T>(n,T{0}),Matrix<T>(n-rank,n),std::move(elimination.pivot_columns)};
    std::vector<std::uint8_t> pivot(n,0);
    for(std::size_t i=0;i<rank;++i){const auto column=result.pivot_columns[i];pivot[column]=1;result.particular[column]=elimination.matrix.row(i)[n];}
    std::size_t basis=0;
    for(std::size_t column=0;column<n;++column) {
        if(pivot[column])continue;
        auto vector=result.kernel.row(basis++);vector[column]=T{1};
        for(std::size_t i=0;i<rank;++i)vector[result.pivot_columns[i]]=T{0}-elimination.matrix.row(i)[column];
    }
    return result;
}
#endif


} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <algorithm>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
#include <cstddef>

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

#ifndef SIRKIT_MATRIX_ADJUGATE_DEFINED
#define SIRKIT_MATRIX_ADJUGATE_DEFINED
template <class T>
Matrix<T> MatrixAdjugate(const Matrix<T> &matrix)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (matrix.rows() != matrix.cols())
    {
        throw std::invalid_argument("MatrixAdjugate: non-square matrix");
    }
#endif
    const auto n = matrix.rows();
    Matrix<T> augmented(n, /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::inverse_augmented_width(n));
    for (std::size_t i = 0; i < n; ++i)
    {
        auto row = augmented.row(i);
        std::copy(matrix.row(i).begin(), matrix.row(i).end(), row.begin());
        row[n + i] = T{1};
    }
    const auto elimination = /*SIRKIT_NS_REWRITE_V1:R:OjpyZWluc2lyazo6ZGV0YWls*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::field_eliminate(std::move(augmented), n, true);
    Matrix<T> result(n, n);
    const auto rank = elimination.rank();
    if (rank + 1 < n)
    {
        return result;
    }
    T scale{1};
    for (const auto &pivot : elimination.pivots)
    {
        scale *= pivot;
    }
    if (elimination.row_swaps % 2 != 0)
    {
        scale = T{0} - scale;
    }
    if (rank == n)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            for (std::size_t j = 0; j < n; ++j)
            {
                result(i, j) = scale * elimination.matrix(i, n + j);
            }
        }
        return result;
    }

    // E A=Rの最終行は0。自由列を1とする右核と、Eの最終行の外積で随伴を復元する。
    std::size_t free_column = 0;
    while (free_column < rank && elimination.pivot_columns[free_column] == free_column)
    {
        ++free_column;
    }
    if ((rank + free_column) % 2 != 0)
    {
        scale = T{0} - scale;
    }
    // 自由列を除く小行列は単位行列。符号込みの1/det(E)が外積を余因子に合わせる。
    const auto left_kernel = elimination.matrix.row(rank).subspan(n);
    const auto fill = [&](std::size_t i, const T &weight)
    {
        const T multiplier = scale * weight;
        for (std::size_t j = 0; j < n; ++j)
        {
            result(i, j) = multiplier * left_kernel[j];
        }
    };
    fill(free_column, T{1});
    for (std::size_t i = 0; i < rank; ++i)
    {
        fill(elimination.pivot_columns[i], T{0} - elimination.matrix(i, free_column));
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
