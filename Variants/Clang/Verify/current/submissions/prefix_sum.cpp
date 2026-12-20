#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://judge.yosupo.jp/problem/static_range_sum

// Library: Algorithm/Prefix_Sum.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Algorithm/Prefix_Sum.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/prefix_sum.md
//
// API一覧
// PrefixSum: std::vectorを渡して要素型を推論できる。
// PrefixSum<T>(values={}): 長さNの配列から累積和を作る。時間・領域O(N)。空配列も可。
// PrefixSum<T>(n,value_at): i=0..n-1の順にvalue_at(i)を1回ずつ呼んで構築。O(n)領域。
// size(): 元の配列の要素数。O(1)。
// prefix(r): [0,r)の和。0<=r<=size()。O(1)。
// sum(l,r): [l,r)の和。0<=l<=r<=size()。O(1)。空区間の和は0。
// T{}は加法の単位元。累積和と差をTで表せること。
// 範囲外の問い合わせはstd::out_of_range。SKIP_RUNTIME_CHECKSで範囲検査を省く。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PREFIX_SUM_DEFINED
#define SIRKIT_PREFIX_SUM_DEFINED

template <class T>
class PrefixSum
{
public:
    explicit PrefixSum(std::span<const T> values = {})
        : PrefixSum(values.size(), [values](std::size_t i) -> const T & { return values[i]; })
    {
    }

    template <class ValueAt>
    PrefixSum(std::size_t n, ValueAt value_at)
    {
        if (n == 0) return;
        if (n >= sums_.max_size()) throw std::length_error("PrefixSum: size");
        // S[0] も保持し、左右どちらの端点もそのまま添字にする。
        sums_.reserve(n + 1);
        T total{};
        sums_.push_back(total);
        for (std::size_t i = 0; i < n; ++i)
        {
            total = total + value_at(i);
            sums_.push_back(total);
        }
    }

    std::size_t size() const noexcept
    {
        return sums_.empty() ? 0 : sums_.size() - 1;
    }

    T prefix(std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (right > size())
        {
            throw std::out_of_range("PrefixSum: prefix end");
        }
#endif
        return prefix_unchecked(right);
    }

    T sum(std::size_t left, std::size_t right) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (left > right || right > size())
        {
            throw std::out_of_range("PrefixSum: range");
        }
#endif
        return prefix_unchecked(right) - prefix_unchecked(left);
    }

private:
    T prefix_unchecked(std::size_t right) const
    {
        return sums_.empty() ? T{} : sums_[right];
    }

    std::vector<T> sums_;
};

template <class T, class Allocator>
PrefixSum(const std::vector<T, Allocator> &)
    -> PrefixSum<T>;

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
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

int main()
{
    VerifyUnsignedDecimalInput input;
    const auto n = input.next();
    const auto q = input.next();
    constexpr std::size_t batch = 4096;
    const PrefixSum<std::uint64_t> sums(n, [&](std::size_t) { return input.next(); });
    // Static Range Sum は全要素が非負で、総和は 5×10^14 以下。
    std::array<char, 21 * batch> buffer;
    for (std::size_t i = 0; i < q; )
    {
        const auto count = std::min(batch, q - i);
        std::array<std::uint32_t, 2 * batch> endpoints;
        for (std::size_t j = 0; j < 2 * count; ++j) endpoints[j] = input.next<true>();
        char *out = buffer.data();
        for (std::size_t j = 0; j < count; ++j)
        {
            const auto left = endpoints[2 * j];
            const auto right = endpoints[2 * j + 1];
            out = verify_write_unsigned(out, sums.sum(left, right));
            *out++ = '\n';
        }
        const auto bytes = static_cast<std::size_t>(out - buffer.data());
        if (std::fwrite(buffer.data(), 1, bytes, stdout) != bytes) return 1;
        i += count;
    }
}
