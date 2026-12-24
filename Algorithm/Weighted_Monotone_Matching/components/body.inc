#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numeric>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_WEIGHTED_MONOTONE_MATCHING_DEFINED
#define SIRKIT_WEIGHTED_MONOTONE_MATCHING_DEFINED

struct WeightedMatchEdge
{
    std::size_t left, right;
    std::int64_t weight;
};

struct WeightedMonotoneMatching
{
    std::int64_t weight;
    std::vector<std::size_t> indices;
};

namespace detail
{
// 比較時に元の候補列を引き直さずに済むよう、位置と入力添字をまとめて並べる。
template <class Position>
inline void weighted_match_sort(std::span<std::size_t> order, std::size_t low, std::size_t high, Position position)
{
    struct Entry
    {
        std::size_t key, id;
    };
    const auto less = [](const Entry &a, const Entry &b)
    {
        return a.key < b.key;
    };
    const auto n = order.size();
    auto entries = std::make_unique_for_overwrite<Entry[]>(n);
    if (n < 16384)
    {
        for (std::size_t i = 0; i < n; ++i)
        {
            entries[i] = {position(i), i};
        }
        std::sort(entries.get(), entries.get() + n, less);
    }
    else
    {
        // 標本の範囲を上位ビットで分け、範囲外にも両端に一つずつ区間を置く。
        const auto bits = std::min(static_cast<int>(std::bit_width(n)) - 6, 10);
        const auto shift = std::max(0, static_cast<int>(std::bit_width(high - low)) - bits);
        const auto count = ((high - low) >> shift) + 3;
        const auto bucket = [&](std::size_t x)
        {
            return x < low ? 0 : (x > high ? count - 1 : ((x - low) >> shift) + 1);
        };
        std::vector<std::size_t> start(count);
        for (std::size_t i = 0; i < n; ++i)
        {
            ++start[bucket(position(i))];
        }
        std::partial_sum(start.begin(), start.end(), start.begin());
        for (auto i = n; i != 0;)
        {
            --i;
            const auto key = position(i);
            entries[--start[bucket(key)]] = {key, i};
        }

        // 区間番号は位置に対して単調非減少なので、区間内だけ整列すればよい。
        auto end = n;
        for (auto i = count; i != 0;)
        {
            const auto begin = start[--i];
            if (!std::is_sorted(entries.get() + begin, entries.get() + end, less))
            {
                std::sort(entries.get() + begin, entries.get() + end, less);
            }
            end = begin;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        order[i] = entries[i].id;
    }
}

inline std::unique_ptr<std::size_t[]> weighted_match_order(std::span<const WeightedMatchEdge> edges, std::size_t minimum,
                                                         std::size_t maximum, std::size_t WeightedMatchEdge::*coordinate)
{
    const auto n = edges.size();
    const auto position = [&](std::size_t i)
    {
        return edges[i].*coordinate;
    };
    auto order = std::make_unique_for_overwrite<std::size_t[]>(n);
    if (maximum - minimum < n)
    {
        std::vector<std::size_t> start(maximum - minimum + 1);
        for (std::size_t i = 0; i < n; ++i)
        {
            ++start[position(i) - minimum];
        }
        std::partial_sum(start.begin(), start.end(), start.begin());
        for (auto i = n; i != 0;)
        {
            --i;
            order[--start[position(i) - minimum]] = i;
        }
        return order;
    }
    const auto less = [&](std::size_t i, std::size_t j)
    {
        return position(i) < position(j);
    };
    if (n <= 64)
    {
        std::iota(order.get(), order.get() + n, std::size_t{0});
        std::sort(order.get(), order.get() + n, less);
        return order;
    }

    // 同じ位置の添字を逆順につなぐ。位置を16種類まで覚え、登録の古い列から先頭を記録する。
    constexpr std::size_t kRecent = 16;
    std::array<std::size_t, kRecent> keys, last;
    std::size_t size = 0;
    std::vector<std::size_t> heads;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto key = position(i);
        auto slot = static_cast<std::size_t>(std::find(keys.begin(), keys.begin() + size, key) - keys.begin());
        if (slot == size)
        {
            if (size == kRecent)
            {
                // 列が増えすぎたら、全候補を比較で整列する。
                if (heads.size() >= n / 16 && heads.size() >= i / 8)
                {
                    const auto [low, high] = std::minmax_element(keys.begin(), keys.end());
                    weighted_match_sort({order.get(), n}, *low, *high, position);
                    return order;
                }
                slot = heads.size() % kRecent;
                heads.push_back(last[slot]);
            }
            else
            {
                ++size;
            }
            keys[slot] = key;
            order[i] = n;
        }
        else
        {
            order[i] = last[slot];
        }
        last[slot] = i;
    }
    heads.insert(heads.end(), last.begin(), last.begin() + size);
    std::sort(heads.begin(), heads.end(), less);
    auto sorted = std::make_unique_for_overwrite<std::size_t[]>(n);
    std::size_t i = 0;
    for (auto head : heads)
    {
        for (auto j = head; j < n; j = order[j])
        {
            sorted[i++] = j;
        }
    }
    return sorted;
}

struct WeightedMatchScan
{
    // Direct は左位置順に並び、右位置を最小値との差で表せるとき。
    std::span<const WeightedMatchEdge> edges;
    std::unique_ptr<std::size_t[]> order;
    std::unique_ptr<unsigned[]> ranks;
    std::size_t minimum;
    unsigned width;

    template <bool Direct = false>
    std::size_t id(std::size_t i) const
    {
        return !Direct && order ? order[i] : i;
    }

    template <bool Direct>
    unsigned rank(std::size_t index) const
    {
        return !Direct && ranks ? ranks[index] : static_cast<unsigned>(edges[index].right - minimum + 1);
    }

    // 残りの重み（全候補が同じ重みなら長さ）が一致し、左右とも小さい候補を逆順に選ぶ。
    template <class Score>
    WeightedMonotoneMatching restore(const Score *score, Score remaining, std::int64_t total) const
    {
        WeightedMonotoneMatching result{total, {}};
        if constexpr (std::is_unsigned_v<Score>)
        {
            result.indices.reserve(remaining);
        }
        for (auto i = edges.size(); remaining > 0;)
        {
            --i;
            if (score[i] != remaining)
            {
                continue;
            }
            const auto index = id(i);
            const auto &edge = edges[index];
            if (!result.indices.empty())
            {
                const auto &next = edges[result.indices.back()];
                if (edge.left >= next.left || edge.right >= next.right)
                {
                    continue;
                }
            }
            result.indices.push_back(index);
            if constexpr (std::is_unsigned_v<Score>)
            {
                --remaining;
            }
            else
            {
                remaining -= edge.weight;
            }
        }
        std::reverse(result.indices.begin(), result.indices.end());
        return result;
    }
};

inline constexpr auto kWeightedMatchOverflow = "weighted_monotone_matching: selected weight overflows";

inline std::int64_t add_weighted_match(std::int64_t best, std::int64_t weight)
{
    if (weight > std::numeric_limits<std::int64_t>::max() - best)
    {
        throw std::overflow_error(kWeightedMatchOverflow);
    }
    return best + weight;
}

template <bool Direct>
inline WeightedMonotoneMatching weighted_match_sums(const WeightedMatchScan &scan)
{
    const auto edges = scan.edges;
    auto score = std::make_unique_for_overwrite<std::int64_t[]>(edges.size());
    std::vector<std::int64_t> tree(scan.width + 1);
    const auto prefix = [&](unsigned r)
    {
        std::int64_t best = 0;
        for (; r != 0; r &= r - 1)
        {
            best = std::max(best, tree[r]);
        }
        return best;
    };
    for (std::size_t i = 0; i < edges.size();)
    {
        const auto first = i;
        const auto left = edges[scan.id<Direct>(i)].left;
        do
        {
            const auto index = scan.id<Direct>(i);
            const auto weight = edges[index].weight;
            score[i] = weight > 0 ? add_weighted_match(prefix(scan.rank<Direct>(index) - 1), weight) : 0;
            ++i;
        } while (i < edges.size() && edges[scan.id<Direct>(i)].left == left);
        // 同じ左位置の候補をすべて照会してから反映する。祖先の最大値は子の最大値以上。
        for (auto j = first; j < i; ++j)
        {
            for (auto r = scan.rank<Direct>(scan.id<Direct>(j)); r <= scan.width && score[j] > tree[r]; r += r & -r)
            {
                tree[r] = score[j];
            }
        }
    }
    const auto total = prefix(scan.width);
    return scan.restore(score.get(), total, total);
}

// 重みがすべて同じなら、長さごとに末尾の右位置の最小値だけを持つ。位置0は長さ0専用。
class WeightedMatchTails
{
    using Word = std::uint64_t;
    std::vector<Word> bits_;
    // 各語で最大の長さ。上の層では空でない語を1ビットずつ表す。
    std::vector<unsigned> last_;
    std::array<std::vector<Word>, std::numeric_limits<unsigned>::digits / 6> occupied_;

    static Word mask(unsigned x)
    {
        return Word{1} << (x & 63);
    }

    // 空かどうかが変わった語だけ上の層へ伝える。位置0を含む最上位の語は空にならない。
    void toggle(unsigned block)
    {
        for (std::size_t level = 0;; ++level)
        {
            auto &word = occupied_[level][block >> 6];
            const auto before = word;
            word ^= mask(block);
            if (before != 0 && word != 0)
            {
                return;
            }
            block >>= 6;
        }
    }

    unsigned previous_block(unsigned block) const
    {
        std::size_t level = 0;
        for (;;)
        {
            const auto word = occupied_[level][block >> 6] & (~Word{0} >> (63 - (block & 63)));
            if (word != 0)
            {
                block = (block & ~63U) + std::bit_width(word) - 1;
                while (level != 0)
                {
                    block = (block << 6) + std::bit_width(occupied_[--level][block]) - 1;
                }
                return block;
            }
            // 位置0のビットは常に立っているため、左に空でないブロックがある。
            block = (block >> 6) - 1;
            ++level;
        }
    }

public:
    explicit WeightedMatchTails(unsigned width)
        : bits_((width >> 6) + 1), last_(bits_.size())
    {
        bits_[0] = 1;
        auto n = width >> 6;
        for (std::size_t level = 0;; ++level)
        {
            n >>= 6;
            occupied_[level].resize(n + 1);
            occupied_[level][0] = 1;
            if (n == 0)
            {
                break;
            }
        }
    }

    unsigned count_before(unsigned x) const
    {
        const auto block = x >> 6;
        // xの語までの最大の長さから、同じ語にあるx以上の末尾の個数を引く。
        return last_[previous_block(block)] - std::popcount(bits_[block] >> (x & 63));
    }

    void replace(unsigned old, unsigned x, unsigned length)
    {
        const auto block = x >> 6;
        if (old != 0)
        {
            const auto from = old >> 6;
            bits_[from] ^= mask(old);
            if (from == block)
            {
                bits_[block] |= mask(x);
                return;
            }
            if (bits_[from] == 0)
            {
                toggle(from);
            }
        }
        // 長さ順は変わらない。別の語に移るなら、元の語の先頭が移動先の語の末尾になる。
        last_[block] = length;
        if (bits_[block] == 0)
        {
            toggle(block);
        }
        bits_[block] |= mask(x);
    }
};

template <bool Direct>
inline WeightedMonotoneMatching weighted_match_lengths(const WeightedMatchScan &scan)
{
    const auto edges = scan.edges;
    auto score = std::make_unique_for_overwrite<unsigned[]>(edges.size());
    WeightedMatchTails active(scan.width);
    const auto missing = scan.width + 1;
    std::vector<unsigned> tails{0, missing}, pending{0, missing}, changed;
    tails.reserve(scan.width + 2);
    pending.reserve(scan.width + 2);
    unsigned length = 0;
    for (std::size_t i = 0; i < edges.size();)
    {
        const auto left = edges[scan.id<Direct>(i)].left;
        do
        {
            const auto x = scan.rank<Direct>(scan.id<Direct>(i));
            const auto k = (tails[length] < x ? length : active.count_before(x)) + 1;
            score[i] = k;
            if (x < pending[k])
            {
                if (pending[k] == tails[k])
                {
                    changed.push_back(k);
                }
                pending[k] = x;
            }
            ++i;
        } while (i < edges.size() && edges[scan.id<Direct>(i)].left == left);
        // 左位置が同じ候補のうち、各長さの最小の右位置だけを反映する。
        for (const auto k : changed)
        {
            auto old = tails[k];
            if (old == missing)
            {
                old = 0;
                ++length;
                tails.push_back(missing);
                pending.push_back(missing);
            }
            tails[k] = pending[k];
            active.replace(old, tails[k], k);
        }
        changed.clear();
    }
    const auto unit = edges.front().weight;
    if (unit > std::numeric_limits<std::int64_t>::max() / static_cast<std::int64_t>(length))
    {
        throw std::overflow_error(kWeightedMatchOverflow);
    }
    return scan.restore(score.get(), length, unit * static_cast<std::int64_t>(length));
}
} // namespace detail

inline WeightedMonotoneMatching maximum_weight_monotone_matching(std::span<const WeightedMatchEdge> edges)
{
    if (edges.empty())
    {
        return {0, {}};
    }
    const auto n = edges.size();
    if (std::adjacent_find(edges.begin(), edges.end(), [](const auto &a, const auto &b)
    {
        return a.left >= b.left || a.right >= b.right;
    }) == edges.end())
    {
        detail::CheckedSegmentArrayCount(n, "weighted_monotone_matching: too many positions");
        WeightedMonotoneMatching result{0, {}};
        result.indices.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto w = edges[i].weight;
            if (w > 0)
            {
                result.weight = detail::add_weighted_match(result.weight, w);
                result.indices.push_back(i);
            }
        }
        return result;
    }
    auto low = edges.front().right, high = low;
    bool ordered = true, uniform = true;
    const auto unit = edges.front().weight;
    for (std::size_t i = 1; i < n; ++i)
    {
        low = std::min(low, edges[i].right);
        high = std::max(high, edges[i].right);
        ordered &= edges[i - 1].left <= edges[i].left;
        uniform &= edges[i].weight == unit;
    }
    detail::WeightedMatchScan scan{edges, {}, {}, low, 0};
    if (high - low < std::min(n, static_cast<std::size_t>(std::numeric_limits<int>::max())))
    {
        scan.width = static_cast<unsigned>(high - low + 1);
    }
    else
    {
        const auto by_right = detail::weighted_match_order(edges, low, high, &WeightedMatchEdge::right);
        scan.ranks = std::make_unique_for_overwrite<unsigned[]>(n);
        std::size_t count = 1;
        auto right = low;
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto index = by_right[i];
            count += right != edges[index].right;
            right = edges[index].right;
            scan.ranks[index] = static_cast<unsigned>(count);
        }
        scan.width = detail::CheckedSegmentArrayCount(count, "weighted_monotone_matching: too many positions");
    }
    if (uniform && unit <= 0)
    {
        return {0, {}};
    }
    if (low == high || (ordered && (edges.front().left == edges.back().left ||
                                    std::ranges::is_sorted(edges, std::greater{}, &WeightedMatchEdge::right))))
    {
        const auto best = std::ranges::max_element(edges, {}, &WeightedMatchEdge::weight);
        if (best->weight <= 0)
        {
            return {0, {}};
        }
        return {best->weight, {static_cast<std::size_t>(best - edges.begin())}};
    }
    if (!ordered)
    {
        const auto [first, last] = std::ranges::minmax_element(edges, {}, &WeightedMatchEdge::left);
        scan.order = detail::weighted_match_order(edges, first->left, last->left, &WeightedMatchEdge::left);
    }
    if (ordered && !scan.ranks)
    {
        return uniform ? detail::weighted_match_lengths<true>(scan) : detail::weighted_match_sums<true>(scan);
    }
    return uniform ? detail::weighted_match_lengths<false>(scan) : detail::weighted_match_sums<false>(scan);
}
#endif
