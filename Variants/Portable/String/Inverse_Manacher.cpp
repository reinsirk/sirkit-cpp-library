// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Inverse_Manacher.cpp
// 参考（回文の対称性と復元）: https://atcoder.jp/contests/abc349/editorial/9782
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/inverse_manacher.md
//
// API一覧
// inverse_manacher(odd, even={}): 指定した最長回文の半径を持つ辞書順最小の非負整数列を返す。
// odd[i]は位置iを中心とする奇数回文の半径（中心を含む）、even[i]はi-1とiの間の偶数回文長の半分。
// 片方が空なら指定した偶奇だけを満たす。両方が空なら空列。復元できなければnullopt。
// 長さnがINT_MAX以上ならlength_error。両方が非空で長さが違えばinvalid_argument。
// SKIP_RUNTIME_CHECKSでは長さの一致だけを検査しない。O(n+1)時間、復元する列のほかはO(1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_INVERSE_MANACHER_DEFINED
#define SIRKIT_INVERSE_MANACHER_DEFINED
namespace detail
{
inline int inverse_manacher_length(std::size_t size)
{
    if (size >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("inverse_manacher: sequence too long");
    }
    return static_cast<int>(size);
}
} // namespace detail

inline std::optional<std::vector<int>> inverse_manacher(
    std::span<const int> odd, std::span<const int> even = {})
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!odd.empty() && !even.empty() && odd.size() != even.size())
    {
        throw std::invalid_argument("inverse_manacher: inconsistent lengths");
    }
#endif
    const int n = detail::inverse_manacher_length(std::max(odd.size(), even.size()));
    // [left,right) に収まる部分は、同じ回文の中で反転した中心と一致する。
    const auto matches = [](int left, int right, int i, int parity, std::span<const int> radii)
    {
        const int known = right - i;
        return known <= parity || std::min(radii[i], known) == std::min(radii[left + known - parity], known);
    };
    // まず偶奇別に検査する。ここで判明する矛盾には復元用の領域が要らない。
    const auto valid = [&](std::span<const int> radii, int parity)
    {
        int left = 0, right = 0;
        for (int i = 0; i < static_cast<int>(radii.size()); ++i)
        {
            const int r = radii[i];
            if (r < parity || r > std::min(i + parity, n - i) || !matches(left, right, i, parity, radii))
            {
                return false;
            }
            if (i + r > right)
            {
                left = i + parity - r;
                right = i + r;
            }
        }
        return true;
    };
    if (!valid(odd, 1) || !valid(even, 0))
    {
        return std::nullopt;
    }
    std::vector<int> result(n);
    // 確定した接頭辞の回文接尾辞を、直前の値ごとに最短のものだけ残す。
    // 長さは少なくとも 0,1,3,7,... と増えるので、禁止値数は bit_width(n) 以下。
    // 選ぶ最小の未使用値もこの上限以下で、unsigned のビット位置に収まる。
    unsigned blocked = 0;
    int left = 0, right = 0;
    const auto extend = [&](int i, int parity, std::span<const int> radii)
    {
        // 両方ある場合は、別の偶奇の回文に収まる場合も調べる。
        if (!odd.empty() && !even.empty() && !matches(left, right, i, parity, radii))
        {
            return false;
        }
        const int r = radii[i], end = i + r;
        if (end < right)
        {
            return true;
        }
        const int begin = i + parity - r;
        // [begin,end) のうち、まだ書いていない部分だけを反転して写す。
        if (end > right)
        {
            const int last = begin + (end - right);
            // 既に不一致の条件があるのは、書き込む先頭 right だけ。
            if ((blocked & (1U << result[last - 1])) != 0)
            {
                return false;
            }
            blocked = 0;
            std::reverse_copy(result.begin() + begin, result.begin() + last, result.begin() + right);
            left = begin;
            right = end;
        }
        if (begin > 0 && end < n)
        {
            // もう1組延ばすと回文ではなくなる。次に書く位置でこの値を禁じる。
            blocked |= 1U << result[begin - 1];
        }
        return true;
    };
    // 文字間、文字上の順で中心を訪ねる。位置 i を決める最後の機会は文字間の直後。
    for (int i = 0; i < n; ++i)
    {
        if (!even.empty() && !extend(i, 0, even))
        {
            return std::nullopt;
        }
        if (i == right)
        {
            result[i] = std::countr_one(blocked);
            blocked = 0;
            left = i;
            right = i + 1;
        }
        if (!odd.empty() && !extend(i, 1, odd))
        {
            return std::nullopt;
        }
    }
    return result;
}
#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
