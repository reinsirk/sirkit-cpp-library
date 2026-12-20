#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
#define NDEBUG
// Verify: https://judge.yosupo.jp/problem/bitwise_xor_convolution

// Library: Math/Walsh_Hadamard.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Math/Walsh_Hadamard.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/walsh_hadamard.md
//
// API一覧
// walsh_hadamard_transform / inverse_walsh_hadamard_transform: std::vectorをそのまま渡せる。spanへの変換時に要素はコピーしない。
// walsh_hadamard_transform(values): 正規化しないXOR変換をその場で実行。値型は加減算が可能なもの。
// inverse_walsh_hadamard_transform(values): 上と同じ変換を行い各係数を配列長で割る。
// bitwise_xor_convolution(left, right): out[k]=Σ_(i^j=k) left[i]*right[j]。入力は同長。
// bitwise_xor_square(values): 同じ入力同士のXOR畳み込み。順変換は1回。
// すべて空列または長さn=2^k。逆変換・積では符号付き整数か、nで割れる係数型を用いる。
// 長さ4096以上の固定法modintは、ACLと同じmod(),val(),raw(int)の規約で32KiBの作業領域を使う。
// 四則演算を定数時間とし、各操作O(n log(n+1))時間、入力配列を除いてO(1)補助領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_WALSH_HADAMARD_DEFINED
#define SIRKIT_WALSH_HADAMARD_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
template <class T>
void WalshStages(T *values, std::size_t n, std::size_t step)
{
    const auto butterfly = [](T &left, T &right)
    {
        const T sum = left + right;
        right = left - right;
        left = sum;
    };
    // 隣接する2段をまとめる。各組の中では下位ビットからの演算順を保つ。
    const auto stage = [&](T *p, std::size_t step)
    {
        auto *a = p;
        auto *b = a + step;
        auto *c = b + step;
        auto *d = c + step;
        for (std::size_t j = 0; j < step; ++j)
        {
            butterfly(a[j], b[j]);
            butterfly(c[j], d[j]);
            butterfly(a[j], c[j]);
            butterfly(b[j], d[j]);
        }
    };
    if (step == 1 && n >= 16)
    {
        for (std::size_t base = 0; base < n; base += 16)
        {
            auto *p = values + base;
            for (std::size_t i = 0; i < 16; i += 4)
            {
                stage(p + i, 1);
            }
            stage(p, 4);
        }
        step = 16;
    }
    for (; step < n / 2; step *= 4)
    {
        for (std::size_t base = 0; base < n; base += 4 * step)
        {
            stage(values + base, step);
        }
    }
    if (step < n)
    {
        for (std::size_t j = 0; j < step; ++j)
        {
            butterfly(values[j], values[step + j]);
        }
    }
}

// 4096項の行を変換し、続いて上位ビットを16列ずつ処理する。
// 1回の変換で足し引きするのは最大4096項。絶対値は2^43未満。
template <class T>
void WalshResidues(T *values, std::size_t n)
{
    constexpr std::size_t block = 4096, lanes = 16;
    constexpr std::int64_t mod = T::mod();
    const auto reduce = [](std::int64_t x)
    {
        const auto positive = static_cast<std::uint64_t>(x + mod * static_cast<std::int64_t>(block));
        if constexpr (mod <= 65536)
        {
            return T::raw(static_cast<int>(positive % mod));
        }
        else
        {
            // 下位15ビットの切り捨てと逆数の丸めによる商の誤差は
            // 2^15/mod + positive/2^47 < 1。剰余は1回の補正で確定する。
            constexpr auto reciprocal = (std::uint64_t{1} << 47) / mod;
            const auto q = static_cast<std::uint32_t>(((positive >> 15) * reciprocal) >> 32);
            constexpr auto p = static_cast<std::uint32_t>(mod);
            const std::uint32_t r = static_cast<std::uint32_t>(positive) - q * p;
            return T::raw(static_cast<int>(r >= p ? r - p : r));
        }
    };
    alignas(64) std::int64_t temp[block];
    const auto rows = n / block;
    const auto height = rows < lanes ? 1 : (rows < block / lanes ? rows : block / lanes);
    const auto group = block * height;
    for (std::size_t base = 0; base < n; base += group)
    {
        auto *p = values + base;
        for (std::size_t row = 0; row < group; row += block)
        {
            for (std::size_t j = 0; j < block; ++j)
            {
                temp[j] = p[row + j].val();
            }
            WalshStages(temp, block, 1);
            for (std::size_t j = 0; j < block; ++j)
            {
                p[row + j] = reduce(temp[j]);
            }
        }
        if (height == 1)
        {
            continue;
        }
        for (std::size_t col = 0; col < block; col += lanes)
        {
            for (std::size_t i = 0; i < height; ++i)
            {
                for (std::size_t j = 0; j < lanes; ++j)
                {
                    temp[i * lanes + j] = p[i * block + col + j].val();
                }
            }
            // 下位4ビットは列番号なので混ぜない。
            for (std::size_t h = lanes; h < height * lanes; h *= 2)
            {
                for (std::size_t i = 0; i < height * lanes; i += 2 * h)
                {
                    for (std::size_t j = i; j < i + h; ++j)
                    {
                        const auto a = temp[j], b = temp[j + h];
                        temp[j] = a + b;
                        temp[j + h] = a - b;
                    }
                }
            }
            for (std::size_t i = 0; i < height; ++i)
            {
                for (std::size_t j = 0; j < lanes; ++j)
                {
                    p[i * block + col + j] = reduce(temp[i * lanes + j]);
                }
            }
        }
    }
    WalshStages(values, n, group);
}
} // namespace sirkit::detail

template <class T, std::size_t Extent>
void walsh_hadamard_transform(std::span<T, Extent> values)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!values.empty() && !std::has_single_bit(values.size()))
    {
        throw std::invalid_argument("walsh_hadamard_transform: size is not a power of two");
    }
#endif
    const auto n = values.size();
    if constexpr (requires(const T &x) {
        typename std::enable_if_t<(T::mod() > 1 && T::mod() <= 2147483647)>;
        requires std::is_integral_v<decltype(T::mod())>;
        requires std::is_same_v<decltype(T::raw(0)), T>;
        requires std::is_integral_v<decltype(x.val())>;
    })
    {
        if (n >= 4096)
        {
            /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WalshResidues(values.data(), n);
            return;
        }
    }
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::WalshStages(values.data(), n, 1);
}

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
template <class T, std::size_t Extent>
    requires std::numeric_limits<T>::is_integer
void NormalizeWalshHadamard(std::span<T, Extent> values)
{
    const auto divisor = std::ssize(values);
    for (auto &value : values)
    {
        value /= divisor;
    }
}

template <class T, std::size_t Extent>
    requires(!std::numeric_limits<T>::is_integer)
void NormalizeWalshHadamard(std::span<T, Extent> values)
{
    const T inverse_length = T{1} / static_cast<T>(values.size());
    for (auto &value : values)
    {
        value *= inverse_length;
    }
}
} // namespace reinsirk::detail

template <class T, std::size_t Extent>
void inverse_walsh_hadamard_transform(std::span<T, Extent> values)
{
    static_assert(!std::numeric_limits<T>::is_integer || std::numeric_limits<T>::is_signed,
                  "use signed integers or a type in which the length is invertible");
    if (values.empty())
    {
        return;
    }
    walsh_hadamard_transform(values);
    /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::NormalizeWalshHadamard(values);
}

template <class T, class Allocator>
    requires(!std::is_same_v<T, bool>)
void walsh_hadamard_transform(std::vector<T, Allocator> &values)
{
    walsh_hadamard_transform(std::span<T>(values));
}

template <class T, class Allocator>
    requires(!std::is_same_v<T, bool>)
void inverse_walsh_hadamard_transform(std::vector<T, Allocator> &values)
{
    inverse_walsh_hadamard_transform(std::span<T>(values));
}

template <class T>
std::vector<T> bitwise_xor_convolution(std::vector<T> left, std::vector<T> right)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (left.size() != right.size())
    {
        throw std::invalid_argument("bitwise_xor_convolution: different lengths");
    }
#endif
    walsh_hadamard_transform(std::span(left));
    walsh_hadamard_transform(std::span(right));
    for (std::size_t i = 0; i < left.size(); ++i)
    {
        left[i] *= right[i];
    }
    inverse_walsh_hadamard_transform(std::span(left));
    return left;
}

template <class T>
std::vector<T> bitwise_xor_square(std::vector<T> values)
{
    walsh_hadamard_transform(std::span(values));
    for (auto &value : values)
    {
        value *= value;
    }
    inverse_walsh_hadamard_transform(std::span(values));
    return values;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify support: Verify/current/common/unsigned_decimal_input.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_INPUT_DEFINED

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>

// 空白区切りの10桁以内の非負整数。入力の末尾には空白がなくてもよい。
class VerifyUnsignedDecimalInput
{
    static constexpr std::size_t capacity = 1 << 17;
    unsigned char buffer_[capacity + 11];
    std::size_t pos_ = 0, end_ = 0;

    void refill()
    {
        if (pos_ > end_) throw std::runtime_error("missing integer");
        end_ -= pos_;
        std::memmove(buffer_, buffer_ + pos_, end_);
        pos_ = 0;
        end_ += std::fread(buffer_ + end_, 1, capacity - end_, stdin);
        std::memset(buffer_ + end_, 0, 11);
    }

public:
    // AtMostEightDigits は8桁以下と保証できる欄だけで指定する。
    template <bool AtMostEightDigits = false>
    std::uint32_t next()
    {
        for (;;)
        {
            if (pos_ + 11 > end_) refill();
            if (pos_ == end_) throw std::runtime_error("missing integer");
            if (buffer_[pos_] > ' ') break;
            ++pos_;
        }
        const auto *p = buffer_ + pos_;
        if (p[1] <= ' ')
        {
            pos_ += 2;
            return *p - '0';
        }
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little)
        {
            std::uint64_t word;
            std::memcpy(&word, p, 8);
            // 数字はビット4が立ち、空白・改行・タブ・番兵では立たない。
            const unsigned len = std::countr_zero(~word & 0x1010101010101010ULL) / 8;
            word <<= ((8 - len) * 8) & 63;
            word &= 0x0f0f0f0f0f0f0f0fULL;
            const auto pairs = (word * 10 + (word >> 8)) & 0x00ff00ff00ff00ffULL;
            const auto quads = (pairs * 100 + (pairs >> 16)) & 0x0000ffff0000ffffULL;
            value = static_cast<std::uint32_t>(quads) * 10000 + static_cast<std::uint32_t>(quads >> 32);
            p += len;
        }
        if constexpr (!AtMostEightDigits || std::endian::native != std::endian::little)
        {
            while (*p > ' ') value = value * 10 + (*p++ - '0');
        }
        pos_ = static_cast<std::size_t>(p - buffer_);
        ++pos_;
        return value;
    }
};
#endif

// Verify support: Verify/current/common/unsigned_decimal_line.hpp
// SPDX-License-Identifier: CC0-1.0
#ifndef SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED
#define SIRKIT_VERIFY_UNSIGNED_DECIMAL_LINE_DEFINED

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

#include <array>
#include <cstddef>
#include <cstdio>

// 空列も含め、空白区切りの非負整数列を1行出力する。
template <class ValueAt>
bool verify_unsigned_line(std::size_t count, ValueAt value_at)
{
    std::array<char, 64 * 1024> buffer;
    char *out = buffer.data();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (out > buffer.data() + buffer.size() - 22)
        {
            const auto bytes = static_cast<std::size_t>(out - buffer.data());
            if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return false;
            out = buffer.data();
        }
        if (i) *out++ = ' ';
        out = verify_write_unsigned(out, value_at(i));
    }
    *out++ = '\n';
    const auto bytes = static_cast<std::size_t>(out - buffer.data());
    return std::fwrite(buffer.data(), 1, bytes, stdout) == bytes;
}
#endif

// ACL: atcoder/modint
#ifndef ATCODER_MODINT_HPP
#define ATCODER_MODINT_HPP 1

#include <cassert>
#include <numeric>
#include <type_traits>

#ifdef _MSC_VER
#include <intrin.h>
#endif

// ACL: atcoder/internal_math
#ifndef ATCODER_INTERNAL_MATH_HPP
#define ATCODER_INTERNAL_MATH_HPP 1

#include <utility>

#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace atcoder {

namespace internal {

// @param m `1 <= m`
// @return x mod m
constexpr long long safe_mod(long long x, long long m) {
    x %= m;
    if (x < 0) x += m;
    return x;
}

// Fast modular multiplication by barrett reduction
// Reference: https://en.wikipedia.org/wiki/Barrett_reduction
// NOTE: reconsider after Ice Lake
struct barrett {
    unsigned int _m;
    unsigned long long im;

    // @param m `1 <= m`
    explicit barrett(unsigned int m) : _m(m), im((unsigned long long)(-1) / m + 1) {}

    // @return m
    unsigned int umod() const { return _m; }

    // @param a `0 <= a < m`
    // @param b `0 <= b < m`
    // @return `a * b % m`
    unsigned int mul(unsigned int a, unsigned int b) const {
        // [1] m = 1
        // a = b = im = 0, so okay

        // [2] m >= 2
        // im = ceil(2^64 / m)
        // -> im * m = 2^64 + r (0 <= r < m)
        // let z = a*b = c*m + d (0 <= c, d < m)
        // a*b * im = (c*m + d) * im = c*(im*m) + d*im = c*2^64 + c*r + d*im
        // c*r + d*im < m * m + m * im < m * m + 2^64 + m <= 2^64 + m * (m + 1) < 2^64 * 2
        // ((ab * im) >> 64) == c or c + 1
        unsigned long long z = a;
        z *= b;
#ifdef _MSC_VER
        unsigned long long x;
        _umul128(z, im, &x);
#else
        unsigned long long x =
            (unsigned long long)(((unsigned __int128)(z)*im) >> 64);
#endif
        unsigned long long y = x * _m;
        return (unsigned int)(z - y + (z < y ? _m : 0));
    }
};

// @param n `0 <= n`
// @param m `1 <= m`
// @return `(x ** n) % m`
constexpr long long pow_mod_constexpr(long long x, long long n, int m) {
    if (m == 1) return 0;
    unsigned int _m = (unsigned int)(m);
    unsigned long long r = 1;
    unsigned long long y = safe_mod(x, m);
    while (n) {
        if (n & 1) r = (r * y) % _m;
        y = (y * y) % _m;
        n >>= 1;
    }
    return r;
}

// Reference:
// M. Forisek and J. Jancina,
// Fast Primality Testing for Integers That Fit into a Machine Word
// @param n `0 <= n`
constexpr bool is_prime_constexpr(int n) {
    if (n <= 1) return false;
    if (n == 2 || n == 7 || n == 61) return true;
    if (n % 2 == 0) return false;
    long long d = n - 1;
    while (d % 2 == 0) d /= 2;
    constexpr long long bases[3] = {2, 7, 61};
    for (long long a : bases) {
        long long t = d;
        long long y = pow_mod_constexpr(a, t, n);
        while (t != n - 1 && y != 1 && y != n - 1) {
            y = y * y % n;
            t <<= 1;
        }
        if (y != n - 1 && t % 2 == 0) {
            return false;
        }
    }
    return true;
}
template <int n> constexpr bool is_prime = is_prime_constexpr(n);

// @param b `1 <= b`
// @return pair(g, x) s.t. g = gcd(a, b), xa = g (mod b), 0 <= x < b/g
constexpr std::pair<long long, long long> inv_gcd(long long a, long long b) {
    a = safe_mod(a, b);
    if (a == 0) return {b, 0};

    // Contracts:
    // [1] s - m0 * a = 0 (mod b)
    // [2] t - m1 * a = 0 (mod b)
    // [3] s * |m1| + t * |m0| <= b
    long long s = b, t = a;
    long long m0 = 0, m1 = 1;

    while (t) {
        long long u = s / t;
        s -= t * u;
        m0 -= m1 * u;  // |m1 * u| <= |m1| * s <= b

        // [3]:
        // (s - t * u) * |m1| + t * |m0 - m1 * u|
        // <= s * |m1| - t * u * |m1| + t * (|m0| + |m1| * u)
        // = s * |m1| + t * |m0| <= b

        auto tmp = s;
        s = t;
        t = tmp;
        tmp = m0;
        m0 = m1;
        m1 = tmp;
    }
    // by [3]: |m0| <= b/g
    // by g != b: |m0| < b/g
    if (m0 < 0) m0 += b / s;
    return {s, m0};
}

// Compile time primitive root
// @param m must be prime
// @return primitive root (and minimum in now)
constexpr int primitive_root_constexpr(int m) {
    if (m == 2) return 1;
    if (m == 167772161) return 3;
    if (m == 469762049) return 3;
    if (m == 754974721) return 11;
    if (m == 998244353) return 3;
    int divs[20] = {};
    divs[0] = 2;
    int cnt = 1;
    int x = (m - 1) / 2;
    while (x % 2 == 0) x /= 2;
    for (int i = 3; (long long)(i)*i <= x; i += 2) {
        if (x % i == 0) {
            divs[cnt++] = i;
            while (x % i == 0) {
                x /= i;
            }
        }
    }
    if (x > 1) {
        divs[cnt++] = x;
    }
    for (int g = 2;; g++) {
        bool ok = true;
        for (int i = 0; i < cnt; i++) {
            if (pow_mod_constexpr(g, (m - 1) / divs[i], m) == 1) {
                ok = false;
                break;
            }
        }
        if (ok) return g;
    }
}
template <int m> constexpr int primitive_root = primitive_root_constexpr(m);

// @param n `n < 2^32`
// @param m `1 <= m < 2^32`
// @return sum_{i=0}^{n-1} floor((ai + b) / m) (mod 2^64)
unsigned long long floor_sum_unsigned(unsigned long long n,
                                      unsigned long long m,
                                      unsigned long long a,
                                      unsigned long long b) {
    unsigned long long ans = 0;
    while (true) {
        if (a >= m) {
            ans += n * (n - 1) / 2 * (a / m);
            a %= m;
        }
        if (b >= m) {
            ans += n * (b / m);
            b %= m;
        }

        unsigned long long y_max = a * n + b;
        if (y_max < m) break;
        // y_max < m * (n + 1)
        // floor(y_max / m) <= n
        n = (unsigned long long)(y_max / m);
        b = (unsigned long long)(y_max % m);
        std::swap(m, a);
    }
    return ans;
}

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_INTERNAL_MATH_HPP

// ACL: atcoder/internal_type_traits
#ifndef ATCODER_INTERNAL_TYPE_TRAITS_HPP
#define ATCODER_INTERNAL_TYPE_TRAITS_HPP 1

#include <cassert>
#include <numeric>
#include <type_traits>

namespace atcoder {

namespace internal {

#ifndef _MSC_VER
template <class T>
using is_signed_int128 =
    typename std::conditional<std::is_same<T, __int128_t>::value ||
                                  std::is_same<T, __int128>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using is_unsigned_int128 =
    typename std::conditional<std::is_same<T, __uint128_t>::value ||
                                  std::is_same<T, unsigned __int128>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using make_unsigned_int128 =
    typename std::conditional<std::is_same<T, __int128_t>::value,
                              __uint128_t,
                              unsigned __int128>;

template <class T>
using is_integral = typename std::conditional<std::is_integral<T>::value ||
                                                  is_signed_int128<T>::value ||
                                                  is_unsigned_int128<T>::value,
                                              std::true_type,
                                              std::false_type>::type;

template <class T>
using is_signed_int = typename std::conditional<(is_integral<T>::value &&
                                                 std::is_signed<T>::value) ||
                                                    is_signed_int128<T>::value,
                                                std::true_type,
                                                std::false_type>::type;

template <class T>
using is_unsigned_int =
    typename std::conditional<(is_integral<T>::value &&
                               std::is_unsigned<T>::value) ||
                                  is_unsigned_int128<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using to_unsigned = typename std::conditional<
    is_signed_int128<T>::value,
    make_unsigned_int128<T>,
    typename std::conditional<std::is_signed<T>::value,
                              std::make_unsigned<T>,
                              std::common_type<T>>::type>::type;

#else

template <class T> using is_integral = typename std::is_integral<T>;

template <class T>
using is_signed_int =
    typename std::conditional<is_integral<T>::value && std::is_signed<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using is_unsigned_int =
    typename std::conditional<is_integral<T>::value &&
                                  std::is_unsigned<T>::value,
                              std::true_type,
                              std::false_type>::type;

template <class T>
using to_unsigned = typename std::conditional<is_signed_int<T>::value,
                                              std::make_unsigned<T>,
                                              std::common_type<T>>::type;

#endif

template <class T>
using is_signed_int_t = std::enable_if_t<is_signed_int<T>::value>;

template <class T>
using is_unsigned_int_t = std::enable_if_t<is_unsigned_int<T>::value>;

template <class T> using to_unsigned_t = typename to_unsigned<T>::type;

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_INTERNAL_TYPE_TRAITS_HPP

namespace atcoder {

namespace internal {

struct modint_base {};
struct static_modint_base : modint_base {};

template <class T> using is_modint = std::is_base_of<modint_base, T>;
template <class T> using is_modint_t = std::enable_if_t<is_modint<T>::value>;

}  // namespace internal

template <int m, std::enable_if_t<(1 <= m)>* = nullptr>
struct static_modint : internal::static_modint_base {
    using mint = static_modint;

  public:
    static constexpr int mod() { return m; }
    static mint raw(int v) {
        mint x;
        x._v = v;
        return x;
    }

    static_modint() : _v(0) {}
    template <class T, internal::is_signed_int_t<T>* = nullptr>
    static_modint(T v) {
        long long x = (long long)(v % (long long)(umod()));
        if (x < 0) x += umod();
        _v = (unsigned int)(x);
    }
    template <class T, internal::is_unsigned_int_t<T>* = nullptr>
    static_modint(T v) {
        _v = (unsigned int)(v % umod());
    }

    int val() const { return _v; }

    mint& operator++() {
        _v++;
        if (_v == umod()) _v = 0;
        return *this;
    }
    mint& operator--() {
        if (_v == 0) _v = umod();
        _v--;
        return *this;
    }
    mint operator++(int) {
        mint result = *this;
        ++*this;
        return result;
    }
    mint operator--(int) {
        mint result = *this;
        --*this;
        return result;
    }

    mint& operator+=(const mint& rhs) {
        _v += rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator-=(const mint& rhs) {
        _v -= rhs._v;
        if (_v >= umod()) _v += umod();
        return *this;
    }
    mint& operator*=(const mint& rhs) {
        unsigned long long z = _v;
        z *= rhs._v;
        _v = (unsigned int)(z % umod());
        return *this;
    }
    mint& operator/=(const mint& rhs) { return *this = *this * rhs.inv(); }

    mint operator+() const { return *this; }
    mint operator-() const { return mint() - *this; }

    mint pow(long long n) const {
        assert(0 <= n);
        mint x = *this, r = 1;
        while (n) {
            if (n & 1) r *= x;
            x *= x;
            n >>= 1;
        }
        return r;
    }
    mint inv() const {
        if (prime) {
            assert(_v);
            return pow(umod() - 2);
        } else {
            auto eg = internal::inv_gcd(_v, m);
            assert(eg.first == 1);
            return eg.second;
        }
    }

    friend mint operator+(const mint& lhs, const mint& rhs) {
        return mint(lhs) += rhs;
    }
    friend mint operator-(const mint& lhs, const mint& rhs) {
        return mint(lhs) -= rhs;
    }
    friend mint operator*(const mint& lhs, const mint& rhs) {
        return mint(lhs) *= rhs;
    }
    friend mint operator/(const mint& lhs, const mint& rhs) {
        return mint(lhs) /= rhs;
    }
    friend bool operator==(const mint& lhs, const mint& rhs) {
        return lhs._v == rhs._v;
    }
    friend bool operator!=(const mint& lhs, const mint& rhs) {
        return lhs._v != rhs._v;
    }

  private:
    unsigned int _v;
    static constexpr unsigned int umod() { return m; }
    static constexpr bool prime = internal::is_prime<m>;
};

template <int id> struct dynamic_modint : internal::modint_base {
    using mint = dynamic_modint;

  public:
    static int mod() { return (int)(bt.umod()); }
    static void set_mod(int m) {
        assert(1 <= m);
        bt = internal::barrett(m);
    }
    static mint raw(int v) {
        mint x;
        x._v = v;
        return x;
    }

    dynamic_modint() : _v(0) {}
    template <class T, internal::is_signed_int_t<T>* = nullptr>
    dynamic_modint(T v) {
        long long x = (long long)(v % (long long)(mod()));
        if (x < 0) x += mod();
        _v = (unsigned int)(x);
    }
    template <class T, internal::is_unsigned_int_t<T>* = nullptr>
    dynamic_modint(T v) {
        _v = (unsigned int)(v % mod());
    }

    int val() const { return _v; }

    mint& operator++() {
        _v++;
        if (_v == umod()) _v = 0;
        return *this;
    }
    mint& operator--() {
        if (_v == 0) _v = umod();
        _v--;
        return *this;
    }
    mint operator++(int) {
        mint result = *this;
        ++*this;
        return result;
    }
    mint operator--(int) {
        mint result = *this;
        --*this;
        return result;
    }

    mint& operator+=(const mint& rhs) {
        _v += rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator-=(const mint& rhs) {
        _v += mod() - rhs._v;
        if (_v >= umod()) _v -= umod();
        return *this;
    }
    mint& operator*=(const mint& rhs) {
        _v = bt.mul(_v, rhs._v);
        return *this;
    }
    mint& operator/=(const mint& rhs) { return *this = *this * rhs.inv(); }

    mint operator+() const { return *this; }
    mint operator-() const { return mint() - *this; }

    mint pow(long long n) const {
        assert(0 <= n);
        mint x = *this, r = 1;
        while (n) {
            if (n & 1) r *= x;
            x *= x;
            n >>= 1;
        }
        return r;
    }
    mint inv() const {
        auto eg = internal::inv_gcd(_v, mod());
        assert(eg.first == 1);
        return eg.second;
    }

    friend mint operator+(const mint& lhs, const mint& rhs) {
        return mint(lhs) += rhs;
    }
    friend mint operator-(const mint& lhs, const mint& rhs) {
        return mint(lhs) -= rhs;
    }
    friend mint operator*(const mint& lhs, const mint& rhs) {
        return mint(lhs) *= rhs;
    }
    friend mint operator/(const mint& lhs, const mint& rhs) {
        return mint(lhs) /= rhs;
    }
    friend bool operator==(const mint& lhs, const mint& rhs) {
        return lhs._v == rhs._v;
    }
    friend bool operator!=(const mint& lhs, const mint& rhs) {
        return lhs._v != rhs._v;
    }

  private:
    unsigned int _v;
    static internal::barrett bt;
    static unsigned int umod() { return bt.umod(); }
};
template <int id> internal::barrett dynamic_modint<id>::bt(998244353);

using modint998244353 = static_modint<998244353>;
using modint1000000007 = static_modint<1000000007>;
using modint = dynamic_modint<-1>;

namespace internal {

template <class T>
using is_static_modint = std::is_base_of<internal::static_modint_base, T>;

template <class T>
using is_static_modint_t = std::enable_if_t<is_static_modint<T>::value>;

template <class> struct is_dynamic_modint : public std::false_type {};
template <int id>
struct is_dynamic_modint<dynamic_modint<id>> : public std::true_type {};

template <class T>
using is_dynamic_modint_t = std::enable_if_t<is_dynamic_modint<T>::value>;

}  // namespace internal

}  // namespace atcoder

#endif  // ATCODER_MODINT_HPP

#include <cstddef>
#include <utility>
#include <vector>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto dimension = input.next<true>();
    const auto size = std::size_t{1} << dimension;
    using Mint = atcoder::modint998244353;
    std::vector<Mint> left(size), right(size);
    for (auto &value : left) value = Mint::raw(static_cast<int>(input.next()));
    for (auto &value : right) value = Mint::raw(static_cast<int>(input.next()));
    const auto result = sirkit::bitwise_xor_convolution(std::move(left), std::move(right));
    return !verify_unsigned_line(size, [&](std::size_t i) { return result[i].val(); });
}
