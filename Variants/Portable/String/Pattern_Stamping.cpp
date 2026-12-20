// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: String/Pattern_Stamping.cpp
// 参考（上書き操作の定義）: https://atcoder.jp/contests/abc329/tasks/abc329_e
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/pattern_stamping.md
//
// API一覧
// pattern_stamping_order(target,stamp): 全位置が未記入の列を、stampによる連続区間の上書きでtargetにする。
// 可能なときは0始まりの開始位置を操作順に返す。作れなければnullopt。空targetには空の操作列を返す。
// 文字の一致はバイト単位で、予約文字はない。操作数は|target|以下。
// n=|target|、m=|stamp|。m>nなら即座に判定。それ以外もO(n+1)時間・領域。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_PATTERN_STAMPING_DEFINED
#define SIRKIT_PATTERN_STAMPING_DEFINED

namespace detail
{
// 各窓の先頭から stamp と一致する長さ。Reverse なら両方を末尾から読む。
// stamp 自身の Z 配列を使うので、区切り用の文字も連結文字列も要らない。
template <bool Reverse>
inline std::vector<std::size_t> stamping_matches(std::string_view target, std::string_view stamp)
{
    const auto n = target.size(), m = stamp.size();
    std::vector<std::size_t> match(n - m + 1), z(m);
    const auto at = [](std::string_view s, std::size_t i)
    {
        return s[Reverse ? s.size() - 1 - i : i];
    };
    const auto fill = [&](std::string_view text, std::vector<std::size_t> &out, std::size_t start)
    {
        std::size_t left = 0, right = 0;
        for (std::size_t i = start; i < out.size(); ++i)
        {
            auto &k = out[i];
            if (i < right)
            {
                k = std::min(z[i - left], right - i);
            }
            while (k < m && k < text.size() - i && at(text, i + k) == at(stamp, k))
            {
                ++k;
            }
            if (i + k > right)
            {
                left = i;
                right = i + k;
            }
        }
    };
    fill(stamp, z, 1);
    fill(target, match, 0);
    return match;
}

template <bool Reverse>
inline void stamping_sweep(std::string_view target, std::string_view stamp,
                           std::vector<unsigned char> &used, std::vector<std::size_t> &order)
{
    const auto n = target.size(), m = stamp.size(), windows = used.size();
    std::vector<std::size_t> suffix;
    std::uint64_t key = 0, word = 0;
    // 最後の 1 語分は文字をそのまま詰めて比較する。ハッシュ衝突はない。
    constexpr std::size_t width = sizeof(std::uint64_t);
    constexpr int bits = std::numeric_limits<unsigned char>::digits;
    constexpr std::uint64_t radix = std::uint64_t{1} + std::numeric_limits<unsigned char>::max();
    const auto first = m - std::min(m, width);
    for (std::size_t j = first; j < m; ++j)
    {
        key = key * radix + static_cast<unsigned char>(stamp[Reverse ? m - j - 1 : j]);
    }
    for (std::size_t j = first; j + 1 < m; ++j)
    {
        word = word * radix + static_cast<unsigned char>(target[Reverse ? n - j - 1 : j]);
    }

    std::size_t budget = n;
    std::size_t right = 0;
    for (std::size_t j = 0; j < windows; ++j)
    {
        // j は走査方向の開始位置、i は元の開始位置。先に選んだ窓が
        // 右端 right まで重なる場合、残った末尾 length 文字だけを調べる。
        const auto i = Reverse ? windows - 1 - j : j;
        const auto length = j + m - std::max(j, right);
        word = word * radix + static_cast<unsigned char>(target[Reverse ? i : i + m - 1]);
        if (Reverse && used[i])
        {
            right = j + m;
            continue;
        }
        const auto shift = (width - std::min(width, length)) * bits;
        if (((word ^ key) & (std::numeric_limits<std::uint64_t>::max() >> shift)) != 0)
        {
            continue;
        }
        if (length > width)
        {
            // 先頭側の直接比較は片道で合計 n 文字まで。以降は逆向きの
            // Z 配列から、窓の末尾が何文字一致するかを定数時間で引く。
            const std::size_t extra = length - width;
            if (extra > budget)
            {
                if (suffix.empty())
                {
                    suffix = stamping_matches<!Reverse>(target, stamp);
                }
                budget = 0;
                if (suffix[windows - 1 - j] < length)
                {
                    continue;
                }
            }
            else
            {
                budget -= extra;
                const auto start = Reverse ? width : m - length;
                if (target.substr(i + start, extra) != stamp.substr(start, extra))
                {
                    continue;
                }
            }
        }
        used[i] = 1;
        order.push_back(i);
        right = j + m;
    }
}

inline std::size_t stamping_bridge(std::string_view stamp, std::string_view gap)
{
    if (gap.size() <= 8)
    {
        return stamp.find(gap);
    }
    const auto matches = stamping_matches<false>(stamp, gap);
    for (std::size_t i = 0; i < matches.size(); ++i)
    {
        if (matches[i] == gap.size())
        {
            return i;
        }
    }
    return std::string_view::npos;
}
} // namespace detail

[[nodiscard]] inline std::optional<std::vector<std::size_t>> pattern_stamping_order(
    std::string_view target, std::string_view stamp)
{
    const std::size_t n = target.size(), m = stamp.size();
    if (n == 0)
    {
        return std::vector<std::size_t>{};
    }
    if (m == 0 || m > n)
    {
        return std::nullopt;
    }

    // 両端はそれぞれ先頭・末尾の窓でしか書き込めない。
    if (target.front() != stamp.front() || target.back() != stamp.back())
    {
        return std::nullopt;
    }
    const std::size_t windows = n - m + 1;
    std::vector<unsigned char> used(windows);
    std::vector<std::size_t> order;
    order.reserve(windows);
    detail::stamping_sweep<false>(target, stamp, used, order);
    if (!used.back())
    {
        return std::nullopt;
    }
    if (order.size() == windows)
    {
        std::ranges::reverse(order);
        return order;
    }
    detail::stamping_sweep<true>(target, stamp, used, order);
    if (!used.front())
    {
        return std::nullopt;
    }

    // 消した窓に挟まれた隙間は、stamp の部分文字列なら一度で消せる。
    std::size_t right = m;
    for (std::size_t i = 1; i < windows; ++i)
    {
        if (!used[i])
        {
            continue;
        }
        if (i > right)
        {
            if (i - right >= m)
            {
                return std::nullopt;
            }
            const auto gap = target.substr(right, i - right);
            const auto offset = detail::stamping_bridge(stamp, gap);
            if (offset == std::string_view::npos)
            {
                return std::nullopt;
            }
            order.push_back(right - offset);
        }
        right = i + m;
    }
    std::ranges::reverse(order);
    return order;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
