// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Range_Majority.cpp
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/range_majority.md
//
// API一覧
// RangeMajoritySet<T>{position,value}: 指定位置の値を置き換える。
// RangeMajorityQuery{left,right}: 半開区間[left,right)の過半数を問い合わせる。
// RangeMajorityOperation<T>: 上の2操作を保持するstd::variant。
// range_majority_queries(values,operations): 操作を順に適用し、問い合わせの答えだけを順番に返す。
// 区間長の半分を超える値を返し、空区間や該当する値がなければnullopt。元のvaluesは変更しない。
// 要素数n、操作数q、更新数u。n+u≤2^32−1。時間O((n+q)log(n+u+2))、領域O(n+q)。
// 計算量は値のコピー・比較をO(1)と数える。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_RANGE_MAJORITY_DEFINED
#define SIRKIT_RANGE_MAJORITY_DEFINED

namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/
{
inline void CheckRangeMajorityCapacity(std::size_t n, std::size_t updates, std::size_t location_limit,
                                       std::size_t candidate_limit)
{
    if (n > std::min(location_limit, candidate_limit / 2))
    {
        throw std::length_error("range_majority_queries: sequence too large");
    }
    if (updates > location_limit - n)
    {
        throw std::length_error("range_majority_queries: too many updates");
    }
}
} // namespace detail

template <class T>
struct RangeMajoritySet
{
    std::size_t position;
    T value;
};

struct RangeMajorityQuery
{
    std::size_t left, right;
};

template <class T>
using RangeMajorityOperation = std::variant<RangeMajoritySet<T>, RangeMajorityQuery>;

template <class T>
std::vector<std::optional<T>> range_majority_queries(
    const std::vector<T> &values, std::span<const std::type_identity_t<RangeMajorityOperation<T>>> operations)
{
    using Index = std::uint32_t;
    struct Location
    {
        T value;
        Index position, event;
    };
    struct Vote
    {
        Index group = 0;
        Index balance = 0;
    };
    const auto n = values.size();
    constexpr auto kMaxIndex = std::numeric_limits<Index>::max();
    std::vector<Location> locations;
    std::vector<Vote> candidates;
    const auto capacity = std::min<std::size_t>(kMaxIndex, locations.max_size());

    std::size_t updates = 0;
    for (const auto &operation : operations)
    {
        updates += std::holds_alternative<RangeMajoritySet<T>>(operation);
    }
    detail::CheckRangeMajorityCapacity(n, updates, capacity, candidates.max_size());
    locations.reserve(n + updates);
    for (std::size_t i = 0; i < n; ++i)
    {
        locations.emplace_back(values[i], static_cast<Index>(i), static_cast<Index>(i));
    }
    for (const auto &operation : operations)
    {
        if (const auto *set = std::get_if<RangeMajoritySet<T>>(&operation))
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (set->position >= n)
            {
                throw std::out_of_range("range_majority_queries: invalid position");
            }
#endif
            locations.emplace_back(set->value, static_cast<Index>(set->position),
                                   static_cast<Index>(locations.size()));
        }
#ifndef SKIP_RUNTIME_CHECKS
        else
        {
            const auto [left, right] = std::get<RangeMajorityQuery>(operation);
            if (left > right || right > n)
            {
                throw std::out_of_range("range_majority_queries: invalid interval");
            }
        }
#endif
    }
    // 同じ値の中だけ位置順が必要。負の整数も符号なしのビット列でまとめられる。
    const auto sort_locations = [&]
    {
        if constexpr (std::is_integral_v<T> && sizeof(T) <= 4)
        {
            if (locations.size() >= 4096)
            {
                const auto bits = std::bit_width(static_cast<Index>(n - 1));
                const auto key = [bits](const Location &p)
                {
                    return (static_cast<std::uint64_t>(static_cast<Index>(p.value)) << bits) | p.position;
                };
                // 全座標で共通の桁は安定整列しても順序が変わらない。
                const auto first = key(locations.front());
                std::uint64_t varying = 0;
                for (const auto &p : locations)
                {
                    varying |= first ^ key(p);
                }
                std::vector<Location> buffer(locations.size());
                for (unsigned shift = 0; shift < 64; shift += 11)
                {
                    if (((varying >> shift) & 2047) == 0)
                    {
                        continue;
                    }
                    const auto digit = [&](const Location &p)
                    {
                        return (key(p) >> shift) & 2047;
                    };
                    Index offsets[2048]{};
                    for (const auto &p : locations)
                    {
                        ++offsets[digit(p)];
                    }
                    Index total = 0;
                    for (auto &offset : offsets)
                    {
                        const auto count = offset;
                        offset = total;
                        total += count;
                    }
                    for (const auto &p : locations)
                    {
                        buffer[offsets[digit(p)]++] = p;
                    }
                    locations.swap(buffer);
                }
                return;
            }
        }
        std::sort(locations.begin(), locations.end(), [](const Location &a, const Location &b)
        {
            return a.value == b.value ? a.position < b.position : a.value < b.value;
        });
    };
    if (updates != 0 || !std::is_sorted(values.begin(), values.end()))
    {
        sort_locations();
    }

    const auto combine = [](Vote a, Vote b) -> Vote
    {
        if (a.group == b.group)
        {
            return {a.group, a.balance + b.balance};
        }
        return a.balance > b.balance ? Vote{a.group, a.balance - b.balance} : Vote{b.group, b.balance - a.balance};
    };

    // 初期値と更新ごとに別の座標を与え、各位置で有効な座標は常に一つだけにする。
    std::vector<Index> replacement(updates), current(n), group_of(locations.size());
    std::vector<std::uint64_t> active(locations.size() / 64 + 1);
    std::vector<Index> counts(active.size());
    std::vector<Index> group_begin;
    candidates.resize(2 * n);
    for (std::size_t i = 0; i < locations.size(); ++i)
    {
        const auto &[value, position, event] = locations[i];
        if (i == 0 || locations[i - 1].value != value)
        {
            group_begin.push_back(static_cast<Index>(i));
        }
        const auto group = static_cast<Index>(group_begin.size() - 1);
        group_of[i] = group;
        if (event < n)
        {
            current[position] = static_cast<Index>(i);
            candidates[n + position] = {group, 1};
            active[i / 64] |= std::uint64_t{1} << (i % 64);
        }
        else
        {
            replacement[event - n] = static_cast<Index>(i);
        }
    }
    group_begin.push_back(static_cast<Index>(locations.size()));

    for (auto i = n; i > 1;)
    {
        --i;
        candidates[i] = combine(candidates[2 * i], candidates[2 * i + 1]);
    }
    for (std::size_t i = 0; i < counts.size(); ++i)
    {
        counts[i] += std::popcount(active[i]);
        const auto parent = i | (i + 1);
        if (parent < counts.size())
        {
            counts[parent] += counts[i];
        }
    }

    const auto modify = [&]<bool Add>(std::size_t index)
    {
        active[index / 64] ^= std::uint64_t{1} << (index % 64);
        for (index /= 64; index < counts.size(); index |= index + 1)
        {
            if constexpr (Add)
            {
                ++counts[index];
            }
            else
            {
                --counts[index];
            }
        }
    };
    const auto prefix_count = [&](std::size_t end)
    {
        const auto mask = (std::uint64_t{1} << (end % 64)) - 1;
        Index count = std::popcount(active[end / 64] & mask);
        end /= 64;
        for (; end != 0; end &= end - 1)
        {
            count += counts[end - 1];
        }
        return count;
    };

    std::vector<std::optional<T>> result;
    std::size_t update_id = 0;
    result.reserve(operations.size() - updates);
    for (const auto &operation : operations)
    {
        if (const auto *set = std::get_if<RangeMajoritySet<T>>(&operation))
        {
            auto &slot = current[set->position];
            const auto next = replacement[update_id++];
            if (group_of[slot] == group_of[next])
            {
                continue;
            }
            modify.template operator()<false>(slot);
            modify.template operator()<true>(next);
            slot = next;

            auto i = n + set->position;
            candidates[i] = {group_of[slot], 1};
            for (i /= 2; i != 0; i /= 2)
            {
                const auto vote = combine(candidates[2 * i], candidates[2 * i + 1]);
                if (vote.balance == candidates[i].balance && vote.group == candidates[i].group)
                {
                    break;
                }
                candidates[i] = vote;
            }
            continue;
        }

        const auto [left, right] = std::get<RangeMajorityQuery>(operation);
        Vote candidate;
        // 異なる値を対にして消しても、過半数の値は消え切らない。
        for (auto a = left + n, b = right + n; a < b; a /= 2, b /= 2)
        {
            if (a % 2 != 0)
            {
                candidate = combine(candidate, candidates[a++]);
            }
            if (b % 2 != 0)
            {
                candidate = combine(candidate, candidates[--b]);
            }
        }
        if (candidate.balance == 0)
        {
            result.emplace_back(std::nullopt);
            continue;
        }

        const auto begin = locations.begin() + group_begin[candidate.group];
        const auto end = locations.begin() + group_begin[static_cast<std::size_t>(candidate.group) + 1];
        const auto half = (right - left) / 2;
        if (candidate.balance <= half)
        {
            if (static_cast<std::size_t>(end - begin) <= half)
            {
                result.emplace_back(std::nullopt);
                continue;
            }
            const auto position_less = [](const Location &coordinate, std::size_t position)
            {
                return coordinate.position < position;
            };
            const auto a = static_cast<std::size_t>(std::lower_bound(begin, end, left, position_less) - locations.begin());
            const auto b = static_cast<std::size_t>(std::lower_bound(begin, end, right, position_less) - locations.begin());
            if (prefix_count(b) - prefix_count(a) <= half)
            {
                result.emplace_back(std::nullopt);
                continue;
            }
        }
        result.emplace_back(begin->value);
    }
    return result;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
