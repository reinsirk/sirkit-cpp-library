// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/Dominance_Chain_Cover.cpp
// 参考（2次元の半順序と最長減少部分列）: https://atcoder.jp/contests/abc457/editorial/20073
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dominance_chain_cover.md
//
// API一覧
// minimum_dominance_chain_count(points,strict_x=false,strict_y=false,x_less={},y_less={}): 全点を覆う単調な列の最小本数。
// dominance_chain_certificate(同じ引数): DominanceChainCertificate{chains,antichain}に最小分割と最大反鎖を復元。
// いずれも点数nに対しO(1+n log(n+1))時間・O(n+1)領域。空入力には0または空の2配列を返す。
// points[i].first, secondを各軸の狭義弱順序で比較。既定は両軸とも非減少、strict_x/yが真の軸は狭義増加。
// 点の参照・比較はO(1)。標準浮動小数点型のNaNは検査時に拒否。重複点も別々の0始まり添字で表す。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_DOMINANCE_CHAIN_CERTIFICATE_TYPE_DEFINED
#define SIRKIT_DOMINANCE_CHAIN_CERTIFICATE_TYPE_DEFINED
struct DominanceChainCertificate
{
    std::vector<std::vector<std::size_t>> chains;
    std::vector<std::size_t> antichain;
};
#endif

#ifndef SIRKIT_DOMINANCE_CHAIN_TAILS_DEFINED
#define SIRKIT_DOMINANCE_CHAIN_TAILS_DEFINED
namespace detail
{
template <class Points, class XLess, class YLess, class Visit>
std::vector<std::size_t> dominance_chain_tails(const Points &points, bool strict_x, bool strict_y, XLess &x_less, YLess &y_less, Visit visit)
{
    const std::size_t n = std::size(points);
    std::vector<std::size_t> order(n);
    for (std::size_t i = 0; i < n; ++i)
    {
#ifndef SKIP_RUNTIME_CHECKS
        const auto check = [](const auto &value)
        {
            if constexpr (std::is_floating_point_v<std::remove_cvref_t<decltype(value)>>)
            {
                if (std::isnan(value))
                {
                    throw std::invalid_argument("dominance chain: NaN coordinate");
                }
            }
        };
        check(points[i].first);
        check(points[i].second);
#endif
        order[i] = i;
    }
    const auto by_x = [&](std::size_t a, std::size_t b) -> bool
    {
        return std::invoke(x_less, points[a].first, points[b].first);
    };
    const auto by_y = [&](std::size_t a, std::size_t b) -> bool
    {
        return std::invoke(y_less, points[a].second, points[b].second);
    };
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
    {
        if (by_x(a, b))
        {
            return true;
        }
        if (by_x(b, a))
        {
            return false;
        }
        return strict_x ? by_y(b, a) : by_y(a, b);
    });

    // 各列の末尾のyを降順に保ち、今の点を追加できる最初の列を探す。
    std::vector<std::size_t> tails;
    std::size_t first = 0;
    for (std::size_t pos = 0; pos < n; ++pos)
    {
        const auto i = order[pos];
        // xが狭義なら、同じxの中では列番号を必ず増やす。重複点も同じ列に入らない。
        if (!strict_x || pos == 0 || by_x(order[pos - 1], i))
        {
            first = 0;
        }
        const auto it = std::partition_point(tails.begin() + static_cast<std::ptrdiff_t>(first), tails.end(), [&](std::size_t j)
        {
            return strict_y ? !by_y(j, i) : by_y(i, j);
        });
        const auto k = static_cast<std::size_t>(it - tails.begin());
        visit(i, k, tails);
        if (it == tails.end())
        {
            tails.push_back(i);
        }
        else
        {
            *it = i;
        }
        first = k + 1;
    }
    return tails;
}
}
#endif

#ifndef SIRKIT_WEAK_DOMINANCE_CHAIN_COUNT_DEFINED
#define SIRKIT_WEAK_DOMINANCE_CHAIN_COUNT_DEFINED
namespace detail
{
// 近くの点だけが入れ替わった場合は、1点につき最大24個をずらして整列する。
// さらに遠くへ移す必要があれば、その点を書き換える前に中止する。
inline bool try_dominance_insertion_sort(std::uint64_t *keys, std::size_t n)
{
    constexpr std::size_t kWindow = 24;
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto key = keys[i];
        if (keys[i - 1] <= key)
        {
            continue;
        }
        if (i > kWindow && keys[i - kWindow - 1] > key)
        {
            return false;
        }
        auto j = i;
        do
        {
            keys[j] = keys[j - 1];
            --j;
        } while (j > 0 && keys[j - 1] > key);
        keys[j] = key;
    }
    return true;
}

// 上位32ビットがx、下位32ビットがy。yから最小値を引いてもxへの借りは出ない。
inline void radix_sort_dominance_keys(std::uint64_t *keys, std::size_t n)
{
    auto min_x = static_cast<std::uint32_t>(keys[0] >> 32), max_x = min_x;
    auto min_y = static_cast<std::uint32_t>(keys[0]);
    std::uint64_t changed = 0;
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto x = static_cast<std::uint32_t>(keys[i] >> 32);
        changed |= keys[i] ^ keys[0];
        min_x = std::min(min_x, x);
        max_x = std::max(max_x, x);
        min_y = std::min(min_y, static_cast<std::uint32_t>(keys[i]));
    }
    // xの最下位桁が全点で同じかどうかは平行移動で変わらない。
    // 残る3桁で、移動後に必要な上位桁数が現在の変化する桁数より少なければ引く。
    const auto x_diff = static_cast<std::uint32_t>(changed >> 32);
    const auto digits = ((x_diff & 0xff00u) != 0) + ((x_diff & 0xff0000u) != 0) +
                        ((x_diff & 0xff000000u) != 0);
    const auto shift = ((max_x - min_x) >> (8 * digits)) == 0 ? min_x : 0;
    const auto low = (std::uint64_t{shift} << 32) | min_y;
    // xの共通する上位桁と、yの共通する下位桁は度数を数える必要もない。
    const auto bits = std::bit_width((max_x - shift) ^ (min_x - shift));
    const auto skip = std::countr_zero(static_cast<std::uint32_t>(changed)) / 8;
    const unsigned passes = 4 + (bits + 7) / 8 - skip;
    std::array<std::array<std::size_t, 256>, 8> offsets{};
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto key = (keys[i] - low) >> (8 * skip);
        for (unsigned d = 0; d < passes; ++d)
        {
            ++offsets[d][(key >> (8 * d)) & 255];
        }
    }
    auto buffer = std::make_unique_for_overwrite<std::uint64_t[]>(n);
    auto *from = keys;
    auto *to = buffer.get();
    for (unsigned d = 0; d < passes; ++d)
    {
        const auto digit = [=](std::uint64_t key)
        {
            return ((key - low) >> (8 * (d + skip))) & 255;
        };
        auto &start = offsets[d];
        if (start[digit(from[0])] == n)
        {
            continue;
        }
        std::size_t sum = 0;
        for (auto &value : start)
        {
            const auto count = value;
            value = sum;
            sum += count;
        }
        for (std::size_t i = 0; i < n; ++i)
        {
            to[start[digit(from[i])]++] = from[i];
        }
        std::swap(from, to);
    }
    if (from != keys)
    {
        std::copy_n(from, n, keys);
    }
}

template <class X, class Y, class Points>
std::size_t weak_dominance_chain_count(const Points &points)
{
    const std::size_t n = std::size(points);
    // 使う先頭n個には直後のループですべて書き込む。
    std::array<std::uint64_t, 64> small;
    auto storage = n > small.size() ? std::make_unique_for_overwrite<std::uint64_t[]>(n) : nullptr;
    auto *keys = storage ? storage.get() : small.data();
    constexpr auto kSign = (std::uint64_t{std::is_signed_v<X>} << 63) | (std::uint64_t{std::is_signed_v<Y>} << 31);
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto x = static_cast<std::uint32_t>(points[i].first);
        const auto y = static_cast<std::uint32_t>(points[i].second);
        keys[i] = ((std::uint64_t{x} << 32) | y) ^ kSign;
    }
    constexpr std::size_t kRadixThreshold = 2048;
    constexpr std::size_t kBranchlessThreshold = 896;
    if (!std::is_sorted(keys, keys + n))
    {
        if (std::is_sorted(std::make_reverse_iterator(keys + n), std::make_reverse_iterator(keys)))
        {
            std::reverse(keys, keys + n);
        }
        else if (n < kRadixThreshold)
        {
            std::sort(keys, keys + n);
        }
        else if (!try_dominance_insertion_sort(keys, n))
        {
            radix_sort_dominance_keys(keys, n);
        }
    }

    // 処理済みの領域に各列の末尾のyを並べる。先頭と末尾で決まる場合は探索不要。
    std::size_t size = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::uint64_t y = static_cast<std::uint32_t>(keys[i]);
        if (size == 0 || keys[size - 1] > y)
        {
            keys[size++] = y;
        }
        else if (keys[0] <= y)
        {
            keys[0] = y;
        }
        else if (n < kBranchlessThreshold)
        {
            *std::lower_bound(keys + 1, keys + size, y, std::greater<>{}) = y;
        }
        else
        {
            // keys[left] > y、keys[left + width] <= y を保ち、探索幅を切り上げて半減する。
            std::size_t left = 0, width = size - 1;
            while (width > 1)
            {
                const auto half = width / 2;
                const auto mid = left + half;
                left = keys[mid] > y ? mid : left;
                width -= half;
            }
            keys[left + 1] = y;
        }
    }
    return size;
}
}
#endif

#ifndef SIRKIT_MINIMUM_DOMINANCE_CHAIN_COUNT_DEFINED
#define SIRKIT_MINIMUM_DOMINANCE_CHAIN_COUNT_DEFINED
template <class Points, class XLess = std::less<>, class YLess = std::less<>>
[[nodiscard]] std::size_t minimum_dominance_chain_count(const Points &points, bool strict_x = false, bool strict_y = false, XLess x_less = {}, YLess y_less = {})
{
    using X = std::remove_cvref_t<decltype(points[0].first)>;
    using Y = std::remove_cvref_t<decltype(points[0].second)>;
    if constexpr (std::is_integral_v<X> && std::is_integral_v<Y> &&
                  sizeof(X) <= sizeof(std::uint32_t) && sizeof(Y) <= sizeof(std::uint32_t) &&
                  std::is_same_v<XLess, std::less<>> && std::is_same_v<YLess, std::less<>>)
    {
        if (!strict_x && !strict_y)
        {
            return detail::weak_dominance_chain_count<X, Y>(points);
        }
    }
    const auto skip = [](auto, auto, const auto &)
    {
    };
    return detail::dominance_chain_tails(points, strict_x, strict_y, x_less, y_less, skip).size();
}
#endif

#ifndef SIRKIT_DOMINANCE_CHAIN_CERTIFICATE_DEFINED
#define SIRKIT_DOMINANCE_CHAIN_CERTIFICATE_DEFINED
template <class Points, class XLess = std::less<>, class YLess = std::less<>>
[[nodiscard]] DominanceChainCertificate dominance_chain_certificate(const Points &points, bool strict_x = false, bool strict_y = false, XLess x_less = {}, YLess y_less = {})
{
    DominanceChainCertificate result;
    std::vector<std::size_t> previous(std::size(points));
    result.antichain = detail::dominance_chain_tails(points, strict_x, strict_y, x_less, y_less, [&](std::size_t i, std::size_t k, const auto &tails)
    {
        if (k == tails.size())
        {
            result.chains.emplace_back();
        }
        result.chains[k].push_back(i);
        if (k != 0)
        {
            // 直前の列の末尾とは同じ列に入れない。その時点の添字を保存する。
            previous[i] = tails[k - 1];
        }
    });
    auto &a = result.antichain;
    for (std::size_t k = a.size(); k > 1; --k)
    {
        a[k - 2] = previous[a[k - 1]];
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
