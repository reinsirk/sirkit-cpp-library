// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Algorithm/LIS_Statistics.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/lis_statistics.md
// 参考（LIS上の位置と候補）: https://miscalc.hatenablog.com/entry/2024/07/25/212618
//
// API一覧
// lis_candidates<Strict=true>(values): LISCandidates{idx,cand}を返す。元の添字もLIS上の位置も0始まり。
// idx[i]は添字iがLISの何番目になるか。使えなければ-1。cand[j]はj番目に使える元の添字の昇順列。
// lis_positions<Strict=true>(values): idxだけを返す。lis_membership<Strict=true>(values): 添字ごとに
// どのLISにも現れない・一部に現れる・全てに現れるをLISMembershipのkNone・kSome・kAllで返す。
// count_lis<Strict=true>(values,modulus=1000000007): LISCount{length,count}。個数は正のmodulusでの余り。
// 同値も添字で区別し、空列には長さ0の解が一つ。Strict=falseで広義増加。比較には狭義弱順序の<を使う。
// 入力長n、LIS長L、比較O(1)なら各O(1+n log(L+1))時間、O(n+1)領域。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_LIS_STATISTICS_DEFINED
#define SIRKIT_LIS_STATISTICS_DEFINED

struct LISCount
{
    std::size_t length;
    std::uint64_t count;
};

enum class LISMembership
{
    kNone,
    kSome,
    kAll,
};

struct LISCandidates
{
    std::vector<std::ptrdiff_t> idx;
    std::vector<std::vector<std::size_t>> cand;
};

namespace detail
{
template <bool Strict, class T>
bool lis_precedes(const T &a, const T &b)
{
    if constexpr (Strict)
    {
        return static_cast<bool>(a < b);
    }
    else
    {
        return !static_cast<bool>(b < a);
    }
}

template <class T>
void validate_lis_entry(const T &value)
{
#ifndef SKIP_RUNTIME_CHECKS
    if constexpr (std::is_floating_point_v<T>)
    {
        if (std::isnan(value))
        {
            throw std::invalid_argument("LIS: NaN input");
        }
    }
#else
    (void)value;
#endif
}

inline std::uint64_t lis_add_mod(std::uint64_t a, std::uint64_t b, std::uint64_t modulus)
{
    const auto gap = modulus - b;
    return a >= gap ? a - gap : a + b;
}

// 各層の最後の添字が、その長さの部分列の最小の末尾値を持つ。
template <bool Strict, class T, class Layer>
std::size_t lis_layer(const std::vector<T> &values, std::size_t i, const std::vector<Layer> &layers)
{
    if (layers.empty() || detail::lis_precedes<Strict>(values[layers.back().last], values[i]))
    {
        return layers.size();
    }
    std::size_t l = 0, r = layers.size() - 1;
    while (l < r)
    {
        const auto mid = l + (r - l) / 2;
        if (detail::lis_precedes<Strict>(values[layers[mid].last], values[i]))
        {
            l = mid + 1;
        }
        else
        {
            r = mid;
        }
    }
    return l;
}

template <bool Strict, class T, class Accept = std::nullptr_t>
std::size_t lis_live_layers(const std::vector<T> &values, std::vector<std::ptrdiff_t> &idx,
                            Accept accept = nullptr)
{
    struct Layer
    {
        std::size_t last;
    };
    std::vector<Layer> layers;
    layers.reserve(values.size());
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        detail::validate_lis_entry(values[i]);
        const auto j = detail::lis_layer<Strict>(values, i, layers);
        idx[i] = static_cast<std::ptrdiff_t>(j);
        if (j == layers.size())
        {
            layers.push_back({i});
        }
        else
        {
            layers[j].last = i;
        }
    }
    // 右にある有効な候補のうち、最も近いものが同じ層の最大値も持つ。
    for (auto &layer : layers)
    {
        layer.last = values.size();
    }
    for (std::size_t i = values.size(); i > 0;)
    {
        --i;
        const auto j = static_cast<std::size_t>(idx[i]);
        if (j + 1 < layers.size())
        {
            const auto next = layers[j + 1].last;
            if (next == values.size() || !detail::lis_precedes<Strict>(values[i], values[next]))
            {
                idx[i] = -1;
                continue;
            }
        }
        if constexpr (!std::is_same_v<Accept, std::nullptr_t>)
        {
            accept(i, layers[j].last);
        }
        layers[j].last = i;
    }
    return layers.size();
}

// 広義増加では、長さが違っても最小の末尾値が同じことがある。
// 末尾値ごとに区間の終端だけを持ち、表に収まらなくなれば通常の二分探索へ移る。
struct LISRuns
{
    // ends[k] は k 番目の末尾値を持つ最後の層の次。64個なら64ビット機で512バイト。
    std::array<std::size_t, 64> ends{};
    std::size_t size = 0;

    template <class T, class Layer>
    std::size_t place(const std::vector<T> &a, std::size_t i, const std::vector<Layer> &layers)
    {
        std::size_t l = 0, r = size;
        while (l < r)
        {
            const auto mid = l + (r - l) / 2;
            if (detail::lis_precedes<false>(a[layers[ends[mid] - 1].last], a[i]))
            {
                l = mid + 1;
            }
            else
            {
                r = mid;
            }
        }
        // j は最初に末尾値が a[i] を超える層。変わるのはこの1層だけ。
        const auto j = l ? ends[l - 1] : 0;
        if (l != 0 && detail::lis_precedes<false>(a[i], a[layers[j - 1].last]))
        {
            // 左の区間と同じ値なら、その右端を1つ伸ばす。
            ++ends[l - 1];
            if (l < size && ends[l] == j + 1)
            {
                --size;
                for (auto k = l; k < size; ++k)
                {
                    ends[k] = ends[k + 1];
                }
            }
        }
        else if (l == size || ends[l] != j + 1)
        {
            // 末尾に新しい区間を足すか、長さ2以上の区間の先頭を切り出す。
            if (size < ends.size())
            {
                for (auto k = size; k > l; --k)
                {
                    ends[k] = ends[k - 1];
                }
                ends[l] = j + 1;
            }
            ++size;
        }
        return j;
    }
};

template <bool Strict, class Word, class T>
LISCount count_lis_layers(const std::vector<T> &values, Word modulus, Word one)
{
    // 同じ層に後から入る値は単調非増加。一度つなげなくなった候補は再び使わない。
    struct Layer
    {
        Word first, last, total;
    };
    struct Item
    {
        Word next, count;
    };
    std::vector<Layer> layers;
    layers.reserve(values.size());
    std::vector<Item> queue(values.size());
    [[maybe_unused]] detail::LISRuns runs;
    [[maybe_unused]] std::size_t hint = 0;
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        detail::validate_lis_entry(values[i]);
        std::size_t j;
        if constexpr (Strict)
        {
            j = detail::lis_layer<true>(values, i, layers);
        }
        else
        {
            if (runs.size <= runs.ends.size())
            {
                j = runs.place(values, i, layers);
            }
            else
            {
                // 直前の列を1要素延ばし、それ以上に長い列は作れない場合。
                const bool extend = detail::lis_precedes<false>(values[i - 1], values[i]) &&
                                    (hint == layers.size() ||
                                     detail::lis_precedes<true>(values[i], values[layers[hint].last]));
                j = extend ? hint : detail::lis_layer<false>(values, i, layers);
            }
            hint = j + 1;
        }
        auto ways = one;
        if (j)
        {
            auto &before = layers[j - 1];
            // 最後の要素は必ず接続できるので、先頭を進めても空にならない。
            while (!detail::lis_precedes<Strict>(values[before.first], values[i]))
            {
                const auto &old = queue[before.first];
                if (before.total < old.count)
                {
                    before.total += modulus - old.count;
                }
                else
                {
                    before.total -= old.count;
                }
                before.first = old.next;
            }
            ways = before.total;
        }
        const auto pos = static_cast<Word>(i);
        queue[i].count = ways;
        if (j == layers.size())
        {
            layers.push_back({pos, pos, ways});
        }
        else
        {
            auto &here = layers[j];
            queue[here.last].next = pos;
            here.last = pos;
            here.total = static_cast<Word>(detail::lis_add_mod(here.total, ways, modulus));
        }
    }
    return {layers.size(), layers.back().total};
}

} // namespace detail

template <bool Strict = true, class T>
std::vector<std::ptrdiff_t> lis_positions(const std::vector<T> &values)
{
    std::vector<std::ptrdiff_t> idx(values.size());
    detail::lis_live_layers<Strict>(values, idx);
    return idx;
}

template <bool Strict = true, class T>
LISCandidates lis_candidates(const std::vector<T> &values)
{
    LISCandidates result;
    result.idx.resize(values.size());
    const auto length = detail::lis_live_layers<Strict>(values, result.idx);
    result.cand.resize(length);
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (result.idx[i] >= 0)
        {
            result.cand[static_cast<std::size_t>(result.idx[i])].push_back(i);
        }
    }
    return result;
}

template <bool Strict = true, class T>
std::vector<LISMembership> lis_membership(const std::vector<T> &values)
{
    std::vector<LISMembership> result(values.size(), LISMembership::kNone);
    std::vector<std::ptrdiff_t> idx(values.size());
    detail::lis_live_layers<Strict>(values, idx,
                                    [&](std::size_t i, std::size_t neighbor)
                                    {
                                        if (neighbor == values.size())
                                        {
                                            result[i] = LISMembership::kAll;
                                        }
                                        else
                                        {
                                            result[neighbor] = LISMembership::kSome;
                                            result[i] = LISMembership::kSome;
                                        }
                                    });
    return result;
}

template <bool Strict = true, class T>
LISCount count_lis(const std::vector<T> &values, std::uint64_t modulus = 1'000'000'007)
{
    if (modulus == 0)
    {
        throw std::invalid_argument("count_lis: modulus must be positive");
    }
    const std::uint64_t one = 1 % modulus;
    if (values.empty())
    {
        return {0, one};
    }
    if constexpr (!Strict)
    {
        if constexpr (!std::is_floating_point_v<T>)
        {
            if (std::is_sorted(values.begin(), values.end(), detail::lis_precedes<true, T>))
            {
                return {values.size(), one};
            }
        }
    }
    // 添字と法がともに32ビットに収まる場合は、層とキューの記憶量を半減する。
    if (std::max<std::uint64_t>(values.size(), modulus) <= UINT32_MAX)
    {
        return detail::count_lis_layers<Strict, std::uint32_t>(values, static_cast<std::uint32_t>(modulus),
                                                              static_cast<std::uint32_t>(one));
    }
    return detail::count_lis_layers<Strict, std::uint64_t>(values, modulus, one);
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
