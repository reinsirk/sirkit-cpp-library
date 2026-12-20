// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Dynamic_Color_Component_Sum.cpp
// 参考（重軽分解による同色連結成分の集計）: https://atcoder.jp/contests/abc460/editorial/21024
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/dynamic_color_component_sum.md
//
// API一覧
// DynamicColorComponentSum(weights, colors, edges): 頂点の重みと色、0始まりの無向木の辺を渡す。構築O(n)時間・領域。
// size()/weight(v)/color(v): 頂点数・頂点の重み・色を返す。O(1)。
// set_color(v,c)/toggle(v): 0または1を設定/反転。toggleは新しい色を返す。
// set_weight(v,x)/add_weight(v,x): 重みを代入/加算する。
// component_sum(v): vと同色の頂点だけで到達できる全頂点（vを含む）の重みの和。
// 更新・成分の集計はO(log(n+1))。重みと和は64ビット幅で計算する。
// 同梱のHierarchicalBitsetは原本のAPI一覧を参照。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_HIERARCHICAL_BITSET_DEFINED
#define SIRKIT_HIERARCHICAL_BITSET_DEFINED

class HierarchicalBitset
{
public:
    explicit HierarchicalBitset(std::size_t n = 0) : length_(n)
    {
        for (auto bits = length_; bits != 0;)
        {
            const auto words = ((bits - 1) >> 6) + 1;
            levels_.emplace_back(words, 0);
            if (words == 1)
            {
                break;
            }
            bits = words;
        }
    }

    explicit HierarchicalBitset(std::string_view bits) : HierarchicalBitset(bits.size())
    {
        for (std::size_t i = 0; i < length_; ++i)
        {
            const char digit = bits[i];
#ifndef SKIP_RUNTIME_CHECKS
            if (digit != '0' && digit != '1')
            {
                throw std::invalid_argument("HierarchicalBitset: invalid digit");
            }
#endif
            if (digit == '1')
            {
                SetBit(levels_[0], i);
                ++count_;
            }
        }
        for (std::size_t level = 1; level < levels_.size(); ++level)
        {
            const auto &lower = levels_[level - 1];
            auto &current = levels_[level];
            for (std::size_t word = 0; word < lower.size(); ++word)
            {
                if (lower[word] != 0)
                {
                    SetBit(current, word);
                }
            }
        }
    }

    HierarchicalBitset(const HierarchicalBitset &) = default;

    HierarchicalBitset(HierarchicalBitset &&other) noexcept
        : levels_(std::move(other.levels_)), length_(std::exchange(other.length_, 0)),
          count_(std::exchange(other.count_, 0))
    {
        other.levels_.clear();
    }

    HierarchicalBitset &operator=(HierarchicalBitset other) noexcept
    {
        levels_.swap(other.levels_);
        std::swap(length_, other.length_);
        std::swap(count_, other.count_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return length_;
    }

    [[nodiscard]] std::size_t count() const noexcept
    {
        return count_;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return count_ == 0;
    }

    [[nodiscard]] bool contains(std::size_t position) const
    {
        CheckPosition(position);
        return (levels_[0][position >> 6] & Mask(position)) != 0;
    }

    bool insert(std::size_t position)
    {
        return Change<true>(position);
    }

    bool erase(std::size_t position)
    {
        return Change<false>(position);
    }

    [[nodiscard]] std::optional<std::size_t> next(std::size_t from) const noexcept
    {
        if (from >= length_)
        {
            return std::nullopt;
        }
        return Find<true>(from);
    }

    [[nodiscard]] std::optional<std::size_t> prev(std::size_t from) const noexcept
    {
        if (length_ == 0)
        {
            return std::nullopt;
        }
        return Find<false>(std::min(from, length_ - 1));
    }

private:
    using Word = std::uint64_t;
    static constexpr Word kAll = ~Word{0};
    std::vector<std::vector<Word>> levels_;
    std::size_t length_, count_ = 0;

    void CheckPosition([[maybe_unused]] std::size_t position) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (position >= length_)
        {
            throw std::out_of_range("HierarchicalBitset: invalid position");
        }
#endif
    }

    static Word Mask(std::size_t position) noexcept
    {
        return Word{1} << (position & 63);
    }

    static void SetBit(std::vector<Word> &words, std::size_t position) noexcept
    {
        words[position >> 6] |= Mask(position);
    }

    template <bool Present>
    bool Change(std::size_t position)
    {
        if (contains(position) == Present)
        {
            return false;
        }
        if constexpr (Present)
        {
            ++count_;
        }
        else
        {
            --count_;
        }
        for (auto &level : levels_)
        {
            auto &word = level[position >> 6];
            if constexpr (Present)
            {
                const auto before = word;
                word |= Mask(position);
                if (before != 0)
                {
                    break;
                }
            }
            else
            {
                word &= ~Mask(position);
                if (word != 0)
                {
                    break;
                }
            }
            position >>= 6;
        }
        return true;
    }

    template <bool Forward>
    static unsigned SelectBit(Word word) noexcept
    {
        if constexpr (Forward)
        {
            return static_cast<unsigned>(std::countr_zero(word));
        }
        else
        {
            return static_cast<unsigned>(std::bit_width(word) - 1);
        }
    }

    template <bool Forward>
    std::size_t Descend(std::size_t level, std::size_t position) const noexcept
    {
        while (level > 0)
        {
            const auto word = levels_[--level][position];
            position = (position << 6) | SelectBit<Forward>(word);
        }
        return position;
    }

    template <bool Forward>
    std::optional<std::size_t> Find(std::size_t position) const noexcept
    {
        for (std::size_t level = 0; level < levels_.size(); ++level)
        {
            const auto block = position >> 6;
            const auto &words = levels_[level];
            if constexpr (Forward)
            {
                // 上位層で最後の語の直後を参照する場合がある。
                if (block >= words.size())
                {
                    return std::nullopt;
                }
            }
            const auto bit = position & 63;
            const auto mask = Forward ? kAll << bit : kAll >> (63 - bit);
            const auto available = words[block] & mask;
            if (available != 0)
            {
                const auto found = (block << 6) | SelectBit<Forward>(available);
                return Descend<Forward>(level, found);
            }
            if constexpr (Forward)
            {
                position = block + 1;
            }
            else
            {
                if (block == 0)
                {
                    return std::nullopt;
                }
                position = block - 1;
            }
        }
        return std::nullopt;
    }
};

#endif

#ifndef SIRKIT_DYNAMIC_COLOR_COMPONENT_SUM_DEFINED
#define SIRKIT_DYNAMIC_COLOR_COMPONENT_SUM_DEFINED

namespace detail
{
inline void check_color_component_capacity(std::size_t n)
{
    // 境界の番兵に n を使う。従来と同じく頂点数は INT_MAX 未満。
    if (n >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        throw std::length_error("DynamicColorComponentSum: too many vertices");
    }
}
}

class DynamicColorComponentSum
{
public:
    using Edge = std::pair<int, int>;

    DynamicColorComponentSum(std::span<const std::int64_t> weights, std::span<const int> colors, std::span<const Edge> edges)
    {
        const std::size_t n = weights.size();
        detail::check_color_component_capacity(n);
#ifndef SKIP_RUNTIME_CHECKS
        if (colors.size() != n)
        {
            throw std::invalid_argument("DynamicColorComponentSum: invalid color count");
        }
        if (edges.size() != n - (n != 0))
        {
            throw std::invalid_argument("DynamicColorComponentSum: invalid edge count");
        }
#endif
        if (n != 0)
        {
            nodes_.resize(n);
            ids_.resize(n);
            Build(Arrange(weights, colors, edges));
        }
    }

    DynamicColorComponentSum(const DynamicColorComponentSum &) = default;

    DynamicColorComponentSum(DynamicColorComponentSum &&other) noexcept
    {
        Swap(other);
    }

    DynamicColorComponentSum &operator=(DynamicColorComponentSum other) noexcept
    {
        Swap(other);
        return *this;
    }

    [[nodiscard]] int size() const noexcept
    {
        return static_cast<int>(nodes_.size());
    }

    [[nodiscard]] int color(int vertex) const
    {
        CheckVertex(vertex);
        return nodes_[ids_[vertex]].color;
    }

    [[nodiscard]] std::int64_t weight(int vertex) const
    {
        CheckVertex(vertex);
        return static_cast<std::int64_t>(nodes_[ids_[vertex]].weight);
    }

    void set_color(int vertex, int new_color)
    {
        CheckVertex(vertex);
        CheckColor(new_color);
        if (nodes_[ids_[vertex]].color != new_color)
        {
            Recolor(vertex, new_color);
        }
    }

    int toggle(int vertex)
    {
        CheckVertex(vertex);
        const int next = nodes_[ids_[vertex]].color ^ 1;
        Recolor(vertex, next);
        return next;
    }

    void set_weight(int vertex, std::int64_t value)
    {
        CheckVertex(vertex);
        AddWeight(vertex, static_cast<Storage>(value) - nodes_[ids_[vertex]].weight);
    }

    void add_weight(int vertex, std::int64_t delta)
    {
        CheckVertex(vertex);
        AddWeight(vertex, static_cast<Storage>(delta));
    }

    [[nodiscard]] std::int64_t component_sum(int vertex) const
    {
        CheckVertex(vertex);
        const int i = ids_[vertex];
        return static_cast<std::int64_t>(Potential(Highest(i), nodes_[i].color));
    }

private:
    using Storage = std::uint64_t;

    struct Node
    {
        Storage weight{}, delta[2]{};
        int parent, head, color;
        int first; // 鎖の先頭だけで使用。最初の色境界か、鎖の末尾より大きい値。
        int prev, next; // 祖先への加算は prev、点の照会は next をたどる。
    };

    std::vector<Node> nodes_;
    std::vector<int> ids_;
    HierarchicalBitset marks_;

    void CheckVertex(int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || vertex >= size())
        {
            throw std::out_of_range("DynamicColorComponentSum: invalid vertex");
        }
#else
        (void)vertex;
#endif
    }

    static void CheckColor(int color)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(color) > 1)
        {
            throw std::invalid_argument("DynamicColorComponentSum: invalid color");
        }
#else
        (void)color;
#endif
    }

    void Swap(DynamicColorComponentSum &other) noexcept
    {
        nodes_.swap(other.nodes_);
        ids_.swap(other.ids_);
        std::swap(marks_, other.marks_);
    }

    // 根以外の葉を順に除き、親と最大の子部分木を求める。残る隣接頂点が
    // 1 個になると、隣接頂点番号の XOR がそのまま親の番号になる。
    std::vector<int> Arrange(std::span<const std::int64_t> weights, std::span<const int> colors,
                             std::span<const Edge> edges)
    {
        const auto n = weights.size();
        std::vector<int> order, parent(n), heavy(n, -1), subtree(n, 1);
        order.reserve(n);
        std::vector<unsigned> degree(n);
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || static_cast<std::size_t>(u) >= n || v < 0 || static_cast<std::size_t>(v) >= n)
            {
                throw std::out_of_range("DynamicColorComponentSum: invalid edge endpoint");
            }
#endif
            ++degree[u];
            ++degree[v];
            parent[u] ^= v;
            parent[v] ^= u;
        }
        for (int start = 1; start < size(); ++start)
        {
            int v = start;
            while (v != 0 && degree[v] == 1)
            {
                const int p = parent[v];
                order.push_back(v);
                degree[v] = 0;
                --degree[p];
                parent[p] ^= v;
                subtree[p] += subtree[v];
                if (heavy[p] < 0 || subtree[heavy[p]] < subtree[v])
                {
                    heavy[p] = v;
                }
                v = p;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (order.size() != n - 1)
        {
            throw std::invalid_argument("DynamicColorComponentSum: not a tree");
        }
#endif
        order.push_back(0);
        // 各重鎖を根に近い方から連続して配置する。親は子より先に並ぶ。
        std::vector<int> sizes;
        sizes.reserve(n);
        for (auto it = order.rbegin(); it != order.rend(); ++it)
        {
            const int first = *it;
            if (first != 0 && heavy[parent[first]] == first)
            {
                continue;
            }
            const int head = static_cast<int>(sizes.size());
            for (int v = first; v != -1; v = heavy[v])
            {
                const int i = static_cast<int>(sizes.size());
                ids_[v] = i;
                sizes.push_back(subtree[v]);
                CheckColor(colors[v]);
                auto &node = nodes_[i];
                node.color = colors[v];
                node.weight = static_cast<Storage>(weights[v]);
                node.parent = v == 0 ? -1 : ids_[parent[v]];
                node.head = head;
                node.first = size();
            }
        }
        return sizes;
    }

    void Build(const std::vector<int> &sizes)
    {
        // 逆順なら子の値が確定済み。delta[c] に、子から色 c で届く和を集める。
        marks_ = HierarchicalBitset(nodes_.size());
        struct Item
        {
            int index, priority;
        };
        std::vector<Item> stack;
        for (int i = size() - 1; i >= 0; --i)
        {
            auto &v = nodes_[i];
            if (v.parent >= 0)
            {
                nodes_[v.parent].delta[v.color] += v.weight + v.delta[v.color];
            }
            if (v.head != i && nodes_[i - 1].color != v.color)
            {
                nodes_[v.head].first = i;
                marks_.insert(i);
            }

            // (below, full] に倍数がある最大の 2 冪で優先度を決める。
            // 単調スタックで左右それぞれの最寄りの高優先度頂点を結ぶ。
            const int full = sizes[i];
            int below = 0;
            if (i + 1 < size() && nodes_[i + 1].head == v.head)
            {
                below = sizes[i + 1];
            }
            const int priority = v.head == i ? std::numeric_limits<unsigned>::digits
                                              : std::bit_width(static_cast<unsigned>(full ^ below));
            while (!stack.empty() && stack.back().priority < priority)
            {
                nodes_[stack.back().index].prev = i;
                stack.pop_back();
            }
            v.next = stack.empty() ? -1 : stack.back().index;
            v.prev = nodes_[v.head].parent;
            stack.push_back({i, priority});
            if (v.head == i)
            {
                stack.clear();
            }
        }
        // next は常に後ろを指す。元の値が残っているうちに差分へ変える。
        for (auto &v : nodes_)
        {
            if (v.next >= 0)
            {
                v.delta[0] -= nodes_[v.next].delta[0];
                v.delta[1] -= nodes_[v.next].delta[1];
            }
        }
    }

    // 重い辺のうち両端が異色のものだけ、子の位置を記録する。
    void Flip(int i)
    {
        auto &first = nodes_[nodes_[i].head].first;
        if (marks_.insert(i))
        {
            first = std::min(first, i);
        }
        else
        {
            marks_.erase(i);
            if (i == first)
            {
                first = static_cast<int>(marks_.next(i).value_or(size()));
            }
        }
    }

    int Highest(int i) const
    {
        for (;;)
        {
            const int head = nodes_[i].head;
            if (nodes_[head].first <= i)
            {
                return static_cast<int>(*marks_.prev(i));
            }
            const int parent = nodes_[head].parent;
            if (parent < 0 || nodes_[parent].color != nodes_[i].color)
            {
                return head;
            }
            i = parent;
        }
    }

    Storage Potential(int i, int color) const
    {
        Storage total = nodes_[i].weight;
        for (; i >= 0; i = nodes_[i].next)
        {
            total += nodes_[i].delta[color];
        }
        return total;
    }

    void Change(int i, int color, Storage delta)
    {
        if (i < 0)
        {
            return;
        }
        int stop = i;
        if (nodes_[i].color == color)
        {
            stop = nodes_[Highest(i)].parent;
            if (stop < 0)
            {
                stop = 0;
            }
        }
        // stop は最初の異色頂点（なければ根）。i と stop の親からそれぞれ
        // 根までの加算を差し引く。合流後は相殺するため、そこまででよい。
        int j = nodes_[stop].parent;
        while (i != j)
        {
            if (i > j)
            {
                nodes_[i].delta[color] += delta;
                i = nodes_[i].prev;
            }
            else
            {
                nodes_[j].delta[color] -= delta;
                j = nodes_[j].prev;
            }
        }
    }

    void Recolor(int vertex, int new_color)
    {
        const int i = ids_[vertex];
        auto &v = nodes_[i];
        if (v.parent >= 0)
        {
            // 自身の色を替える前に、両色の部分木和を 1 回の走査で取り出す。
            Storage total[2] = {v.weight, v.weight};
            for (int j = i; j >= 0; j = nodes_[j].next)
            {
                total[0] += nodes_[j].delta[0];
                total[1] += nodes_[j].delta[1];
            }
            Change(v.parent, v.color, Storage{} - total[v.color]);
            Change(v.parent, new_color, total[new_color]);
        }
        v.color = new_color;
        if (v.head != i)
        {
            Flip(i);
        }
        if (i + 1 < size() && nodes_[i + 1].head == v.head)
        {
            Flip(i + 1);
        }
    }

    void AddWeight(int vertex, Storage delta)
    {
        const int i = ids_[vertex];
        auto &v = nodes_[i];
        v.weight += delta;
        Change(v.parent, v.color, delta);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
