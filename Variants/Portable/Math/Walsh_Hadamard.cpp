// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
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
