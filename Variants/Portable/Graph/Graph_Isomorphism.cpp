// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: Graph/Graph_Isomorphism.cpp
// 参考（色の細分と頂点の個別化）: https://pallini.di.uniroma1.it/Introduction.html
// 参考（分割に使う色の選択）: https://arxiv.org/abs/1509.08251
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/graph_isomorphism.md
//
// API一覧
// graph_isomorphism(n,first,second,directed=false,first_colors={},second_colors={}):
//   同型なら first の各頂点を second の頂点に写す置換を1つ返す。同型でなければnullopt。
// graphs_isomorphic(n,first,second,directed=false,first_colors={},second_colors={}): 同型かを返す。
//   mは両グラフの辺数の和。探索した節点数をSとしてO((S+1)(n+m+1)log(n+2))時間。最悪は階乗規模。
// is_graph_isomorphism(mapping,first,second,directed=false,first_colors={},second_colors={}):
//   mappingの長さをnとして置換と色、全辺を照合する。O(n+m+1)時間。3関数ともO(n+m+1)領域。
// 頂点は0始まり。無向辺は1本につき1回。自己ループと多重辺を許す。空の色列は全頂点が色0。
// nはINT_MAX/2以下、各グラフの辺数はINT_MAX/4以下。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_GRAPH_ISOMORPHISM_DEFINED
#define SIRKIT_GRAPH_ISOMORPHISM_DEFINED

namespace detail
{
using IsomorphismEdges = std::span<const std::pair<int, int>>;
using IsomorphismLabels = std::span<const int>;

inline void check_isomorphism_sizes(std::size_t n, std::size_t m, std::size_t k)
{
    constexpr std::size_t limit = std::numeric_limits<int>::max();
    if (n > limit / 2 || m > limit / 4 || k > limit / 4)
    {
        throw std::length_error("graph_isomorphism: input too large");
    }
}
inline void check_isomorphism_graph(int n, IsomorphismEdges edges, IsomorphismLabels colors)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (!colors.empty() && colors.size() != static_cast<std::size_t>(n))
    {
        throw std::invalid_argument("graph_isomorphism: wrong number of vertex colors");
    }
    for (auto [u, v] : edges)
    {
        if (u < 0 || u >= n || v < 0 || v >= n)
        {
            throw std::out_of_range("graph_isomorphism: invalid endpoint");
        }
    }
#else
    (void)n;
    (void)edges;
    (void)colors;
#endif
}
inline int isomorphism_color(IsomorphismLabels colors, int x)
{
    return colors.empty() ? 0 : colors[x];
}

// 2つのグラフを並べ、後者の頂点番号だけnを足して扱う。
class IsomorphismArcs
{
    std::vector<int> offset_, to_;

public:
    IsomorphismArcs() = default;
    IsomorphismArcs(int n, IsomorphismEdges first, IsomorphismEdges second, bool directed, bool reverse)
        : offset_(2 * n + 1)
    {
        auto visit = [&](auto add)
        {
            auto put = [&](IsomorphismEdges edges, int base)
            {
                for (auto [a, b] : edges)
                {
                    if (reverse)
                    {
                        std::swap(a, b);
                    }
                    add(base + a, base + b);
                    if (!directed)
                    {
                        add(base + b, base + a);
                    }
                }
            };
            put(first, 0);
            put(second, n);
        };
        visit(
            [&](int x, int)
            {
                ++offset_[x + 1];
            });
        for (int x = 1; x <= 2 * n; ++x)
        {
            offset_[x] += offset_[x - 1];
        }
        to_.resize(offset_.back());
        auto next = offset_;
        visit(
            [&](int x, int y)
            {
                to_[next[x]++] = y;
            });
    }
    std::span<const int> operator[](int x) const
    {
        return std::span<const int>(to_).subspan(offset_[x], offset_[x + 1] - offset_[x]);
    }
};

// 出次数が等しい2行を比較する。頂点ごとに辺の本数を足し引きし、不一致時も差を消す。
inline bool isomorphism_row(const IsomorphismArcs &out, int n, int x, IsomorphismLabels mapping,
                            std::vector<int> &balance)
{
    const auto first = out[x], second = out[n + mapping[x]];
    for (int v : first)
    {
        ++balance[mapping[v]];
    }
    for (int v : second)
    {
        if (--balance[v - n] < 0)
        {
            balance[v - n] = 0;
            for (int u : first)
            {
                balance[mapping[u]] = 0;
            }
            return false;
        }
    }
    return true;
}

// 64頂点までの単純グラフ。1頂点の対応を決めるたびに、未対応の各頂点の
// 候補を1語の積集合で絞る。探索が長引くときは色の細分に切り替える。
class SmallGraphIsomorphism
{
    using Word = std::uint64_t;
    using Masks = std::array<Word, 64>;
    struct Arcs
    {
        Masks out{}, in{};
        bool build(IsomorphismEdges edges, bool directed)
        {
            for (auto [x, y] : edges)
            {
                if (x == y || (out[x] & bit(y)) != 0)
                {
                    return false;
                }
                out[x] |= bit(y);
                in[y] |= bit(x);
                if (!directed)
                {
                    out[y] |= bit(x);
                    in[x] |= bit(y);
                }
            }
            return true;
        }
    };
    Arcs a_, b_;
    int budget_ = 0;
    static constexpr Word bit(int x)
    {
        return Word{1} << x;
    }
    static int pop(Word &set)
    {
        int v = std::countr_zero(set);
        set &= set - 1;
        return v;
    }
    template <bool Directed>
    bool search(Word free, int x, const Masks &possible, std::vector<int> &answer)
    {
        if ((--budget_) < 0)
        {
            return false;
        }
        free ^= bit(x);
        Word choices = possible[x];
        while (choices != 0)
        {
            int y = pop(choices);
            answer[x] = y;
            if (free == 0)
            {
                return true;
            }
            Masks child;
            int least = 65, next = -1;
            Word vertices = free;
            while (vertices != 0)
            {
                int v = pop(vertices);
                Word candidates = possible[v] & ~bit(y);
                candidates &= (a_.out[x] & bit(v)) ? b_.out[y] : ~b_.out[y];
                if constexpr (Directed)
                {
                    candidates &= (a_.in[x] & bit(v)) ? b_.in[y] : ~b_.in[y];
                }
                child[v] = candidates;
                int size = std::popcount(candidates);
                if (size < least)
                {
                    least = size;
                    next = v;
                }
                if (size == 0)
                {
                    break;
                }
            }
            if (least != 0 && search<Directed>(free, next, child, answer))
            {
                return true;
            }
            if (budget_ < 0)
            {
                break;
            }
        }
        return false;
    }

public:
    // false のときだけ一般の探索へ進む。true は「同型・非同型を確定した」。
    bool decide(int n, IsomorphismEdges first, IsomorphismEdges second, bool directed, IsomorphismLabels left,
                IsomorphismLabels right, std::optional<std::vector<int>> &result)
    {
        if (!a_.build(first, directed) || !b_.build(second, directed))
        {
            return false;
        }
        Masks possible{}, out_degree{}, in_degree{};
        for (int y = 0; y < n; ++y)
        {
            out_degree[std::popcount(b_.out[y])] |= bit(y);
            in_degree[std::popcount(b_.in[y])] |= bit(y);
        }
        int least = 65, start = -1;
        for (int x = 0; x < n; ++x)
        {
            possible[x] = out_degree[std::popcount(a_.out[x])] & in_degree[std::popcount(a_.in[x])];
            if (!left.empty() || !right.empty())
            {
                Word candidates = possible[x];
                while (candidates != 0)
                {
                    int y = pop(candidates);
                    if (isomorphism_color(left, x) != isomorphism_color(right, y))
                    {
                        possible[x] ^= bit(y);
                    }
                }
            }
            int size = std::popcount(possible[x]);
            if (size == 0)
            {
                return true;
            }
            if (size < least)
            {
                least = size;
                start = x;
            }
        }
        // 正則で最初の候補が全く減らないときは、2辺で届く頂点数を比べる。
        if (least == n)
        {
            auto reach = [](const Masks &edges, int x)
            {
                Word around = edges[x], to = 0;
                while (around != 0)
                {
                    to |= edges[pop(around)];
                }
                return std::popcount(to);
            };
            int count = reach(a_.out, start);
            Word test = possible[start];
            while (test != 0)
            {
                int y = pop(test);
                if (reach(b_.out, y) != count)
                {
                    possible[start] ^= bit(y);
                }
            }
            if (possible[start] == 0)
            {
                return true;
            }
        }
        budget_ = 8 * n;
        std::vector<int> answer(n);
        Word unused = n == 64 ? ~Word{0} : bit(n) - 1;
        if (directed ? search<true>(unused, start, possible, answer)
                     : search<false>(unused, start, possible, answer))
        {
            result = std::move(answer);
        }
        return budget_ >= 0;
    }
};

class GraphIsomorphismSearch
{
    struct Cell
    {
        int begin, end, parent;
        int touched = 0;
        bool pending = false;
        int size() const
        {
            return end - begin;
        }
    };
    struct Bucket
    {
        int size = 0, balance = 0, next = 0;
    };
    struct Choice
    {
        int checkpoint, pivot, previous;
    };
    int n_;
    bool directed_, paths_only_;
    IsomorphismArcs out_, in_;
    using Key = std::array<int, 4>;
    std::vector<Key> key_;
    std::vector<int> mapping_, balance_;

    // 各色は order_ 上の連続区間。分割した末尾を後で元の色へ戻せる。
    std::vector<Cell> cells_;
    std::vector<int> order_, position_, color_, pending_, counts_;
    std::vector<Bucket> buckets_;
    std::vector<int> splitter_, affected_, tail_, keys_;
    std::vector<Choice> choices_;

    void move_to(int x, int index)
    {
        int y = order_[index];
        std::swap(order_[position_[x]], order_[index]);
        std::swap(position_[x], position_[y]);
    }
    void enqueue(int id)
    {
        pending_.push_back(id);
        cells_[id].pending = true;
    }
    int split_tail(int id, int length)
    {
        int next = static_cast<int>(cells_.size());
        int end = cells_[id].end;
        cells_[id].end -= length;
        cells_.push_back({end - length, end, id});
        for (int i = end - length; i < end; ++i)
        {
            color_[order_[i]] = next;
        }
        return next;
    }
    // 参照した色から辺が届く頂点だけを末尾に寄せた。0本の部分は走査しない。
    bool subdivide(int id)
    {
        Cell &cell = cells_[id];
        if (cell.size() == 2)
        {
            int &a = counts_[order_[cell.begin]];
            int &b = counts_[order_[cell.begin + 1]];
            bool same = a == b;
            a = b = cell.touched = 0;
            return same;
        }
        tail_.assign(order_.begin() + cell.end - cell.touched, order_.begin() + cell.end);
        cell.touched = 0;
        keys_.clear();
        for (int x : tail_)
        {
            int k = counts_[x];
            Bucket &bucket = buckets_[k];
            if (bucket.size++ == 0)
            {
                keys_.push_back(k);
            }
            bucket.balance += (x < n_ ? 1 : -1);
        }
        int end = cell.end;
        bool valid = true;
        for (int k : keys_)
        {
            auto &b = buckets_[k];
            valid &= b.balance == 0;
            end -= b.size;
            b.next = end;
        }
        for (int x : tail_)
        {
            int i = buckets_[counts_[x]].next++;
            order_[i] = x;
            position_[x] = i;
            counts_[x] = 0;
        }
        const int start = static_cast<int>(cells_.size());
        for (int k : keys_)
        {
            int length = buckets_[k].size;
            buckets_[k] = {};
            if (valid && length < cells_[id].size())
            {
                split_tail(id, length);
            }
        }
        // 元の色が待機中なら全部。それ以外は差で求まる最大の1色を省く。
        int omit = cells_[id].pending ? -1 : id;
        for (int i = start; i < static_cast<int>(cells_.size()); ++i)
        {
            int add = i;
            if (omit >= 0 && cells_[omit].size() < cells_[i].size())
            {
                std::swap(add, omit);
            }
            enqueue(add);
        }
        return valid;
    }
    bool refine_by(const IsomorphismArcs &arcs)
    {
        affected_.clear();
        for (int x : splitter_)
        {
            for (int y : arcs[x])
            {
                if (counts_[y]++ != 0)
                {
                    continue;
                }
                int id = color_[y];
                Cell &cell = cells_[id];
                if (cell.touched++ == 0)
                {
                    affected_.push_back(id);
                }
                move_to(y, cell.end - cell.touched);
            }
        }
        bool valid = true;
        // 不一致を見つけても全ての作業用カウンタを0へ戻す。
        for (int id : affected_)
        {
            valid &= subdivide(id);
        }
        return valid;
    }
    bool refine(int size)
    {
        // 全て1対1に決まれば、残りの細分は全辺の照合で代用できる。
        while (!pending_.empty() && static_cast<int>(cells_.size()) < size)
        {
            int id = pending_.back();
            pending_.pop_back();
            cells_[id].pending = false;
            // 自分自身も分割され得るので、入辺と出辺の両方で元の集合を使う。
            splitter_.assign(order_.begin() + cells_[id].begin, order_.begin() + cells_[id].end);
            if (!refine_by(out_) || (directed_ && !refine_by(in_)))
            {
                return false;
            }
        }
        return true;
    }
    void undo(int checkpoint)
    {
        for (int id : pending_)
        {
            cells_[id].pending = false;
        }
        pending_.clear();
        while (static_cast<int>(cells_.size()) > checkpoint)
        {
            Cell cell = cells_.back();
            cells_.pop_back();
            cells_[cell.parent].end = cell.end;
            for (int i = cell.begin; i < cell.end; ++i)
            {
                color_[order_[i]] = cell.parent;
            }
        }
    }
    // 区間内の並びは復元せず、前回より大きい頂点番号から相手を探す。
    bool advance()
    {
        while (!choices_.empty())
        {
            auto &[checkpoint, x, previous] = choices_.back();
            undo(checkpoint);
            int id = color_[x];
            int next = 2 * n_;
            for (int i = cells_[id].begin; i < cells_[id].end; ++i)
            {
                int y = order_[i];
                if (y > previous)
                {
                    next = std::min(next, y);
                }
            }
            if (next == 2 * n_)
            {
                choices_.pop_back();
                continue;
            }
            previous = next;
            move_to(x, cells_[id].end - 2);
            move_to(next, cells_[id].end - 1);
            enqueue(split_tail(id, 2));
            return true;
        }
        return false;
    }
    void pair_by_color()
    {
        for (const auto &cell : cells_)
        {
            int j = cell.begin;
            for (int i = cell.begin; i < cell.end; ++i)
            {
                int x = order_[i];
                if (x >= n_)
                {
                    continue;
                }
                while (order_[j] < n_)
                {
                    ++j;
                }
                mapping_[x] = order_[j++] - n_;
            }
        }
    }
    int mismatch(IsomorphismLabels first)
    {
        for (int x : first)
        {
            if (!isomorphism_row(out_, n_, x, mapping_, balance_))
            {
                return x;
            }
        }
        return -1;
    }
    // 同じ色の隣を両側から同時にたどる。対称な枝の多い木や閉路では
    // 対応を一度に決められる。一般のグラフで失敗しても棄却には使わない。
    bool try_neighbors(IsomorphismLabels first, IsomorphismLabels second)
    {
        // 各グラフに1頂点ずつの色は既に確定している。そこを除くと、
        // 1つの中心に多数の同じ枝が付く場合も枝ごとに処理できる。
        for (const auto &cell : cells_)
        {
            if (cell.size() == 2)
            {
                counts_[order_[cell.begin]] = counts_[order_[cell.begin + 1]] = -1;
            }
        }
        splitter_.clear();
        auto pair = [&](int x, int y)
        {
            splitter_.push_back(x);
            mapping_[x] = y - n_;
            counts_[x] = counts_[y] = -1;
        };
        auto extend = [&](int x, const IsomorphismArcs &arcs)
        {
            const auto target = arcs[n_ + mapping_[x]];
            // 未対応の隣を色別のリストにする。多重辺でも各頂点は1回だけ入れる。
            for (int y : target)
            {
                if (counts_[y] == 0)
                {
                    int &head = cells_[color_[y]].touched;
                    counts_[y] = head + 1;
                    head = y;
                }
            }
            bool ok = true;
            for (int v : arcs[x])
            {
                if (counts_[v] != 0)
                {
                    continue;
                }
                int &head = cells_[color_[v]].touched;
                if (head == 0)
                {
                    ok = false;
                    break;
                }
                int y = head;
                head = counts_[y] - 1;
                pair(v, y);
            }
            for (int y : target)
            {
                if (counts_[y] > 0)
                {
                    cells_[color_[y]].touched = 0;
                    counts_[y] = 0;
                }
            }
            return ok;
        };
        bool ok = true;
        std::size_t processed = 0;
        for (const auto &cell : cells_)
        {
            int j = cell.begin;
            for (int i = cell.begin; ok && i < cell.end; ++i)
            {
                int seed = order_[i];
                if (seed >= n_ || counts_[seed] != 0)
                {
                    continue;
                }
                while (order_[j] < n_ || counts_[order_[j]] != 0)
                {
                    ++j;
                }
                pair(seed, order_[j++]);
                while (ok && processed < splitter_.size())
                {
                    int x = splitter_[processed++];
                    ok = extend(x, out_) && (!directed_ || extend(x, in_));
                }
            }
        }
        for (int v : first)
        {
            counts_[v] = 0;
        }
        for (int v : second)
        {
            counts_[v] = 0;
        }
        return ok && mismatch(first) < 0;
    }
    // 確定した頂点を取り除いても、各頂点からそこへの本数と逆向きの本数は
    // 安定した色に含まれる。残った成分を独立に照合し、探索の直積を避ける。
    bool match_remainder()
    {
        std::vector<int> left, right, labels;
        for (int id = 0; id < static_cast<int>(cells_.size()); ++id)
        {
            const Cell &cell = cells_[id];
            for (int i = cell.begin; i < cell.end; ++i)
            {
                int v = order_[i];
                if (cell.size() == 2)
                {
                    position_[v] = -1;
                }
                else
                {
                    auto &side = v < n_ ? left : right;
                    position_[v] = static_cast<int>(side.size());
                    side.push_back(v);
                }
            }
            if (cell.size() > 2)
            {
                labels.insert(labels.end(), cell.size() / 2, id);
            }
        }
        auto induced = [&](IsomorphismLabels vertices)
        {
            std::vector<std::pair<int, int>> edges;
            for (int x : vertices)
            {
                for (int y : out_[x])
                {
                    if (position_[y] >= 0)
                    {
                        edges.emplace_back(position_[x], position_[y]);
                    }
                }
            }
            return edges;
        };
        // 無向辺は両向きの弧として格納済み。作り直すのはこの1段に限る。
        auto p = GraphIsomorphismSearch(static_cast<int>(left.size()), induced(left), induced(right), true,
                                        labels, labels)
                     .solve(false);
        if (!p)
        {
            return false;
        }
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            mapping_[left[i]] = right[(*p)[i]] - n_;
        }
        return true;
    }
    bool match_component(IsomorphismLabels first, IsomorphismLabels second, bool allow_split)
    {
        int size = static_cast<int>(first.size());
        for (int i = 0; i < size; ++i)
        {
            mapping_[first[i]] = second[i] - n_;
        }
        if (mismatch(first) < 0)
        {
            return true;
        }
        cells_.clear();
        pending_.clear();
        choices_.clear();
        cells_.reserve(size);
        pending_.reserve(size);
        splitter_.reserve(2 * size);
        for (int i = 0; i < size; ++i)
        {
            if (i == 0 || key_[first[i]] != key_[first[i - 1]])
            {
                enqueue_new_color(2 * i);
            }
            cells_.back().end += 2;
            order_[2 * i] = first[i];
            order_[2 * i + 1] = second[i];
        }
        for (int id : pending_)
        {
            for (int i = cells_[id].begin; i < cells_[id].end; ++i)
            {
                color_[order_[i]] = id;
                position_[order_[i]] = i;
            }
        }
        do
        {
            if (refine(size))
            {
                pair_by_color();
                int pivot = mismatch(first);
                if (pivot < 0)
                {
                    return true;
                }
                if (static_cast<int>(cells_.size()) == size)
                {
                    continue;
                }
                if (choices_.empty())
                {
                    if (try_neighbors(first, second))
                    {
                        return true;
                    }
                    if (allow_split && std::any_of(cells_.begin(), cells_.end(),
                                                   [](const Cell &c)
                                                   {
                                                       return c.size() == 2;
                                                   }))
                    {
                        return match_remainder();
                    }
                }

                // 単独の頂点なら、その頂点から各相手への本数が細分で既に一致している。
                choices_.push_back({static_cast<int>(cells_.size()), pivot, n_ - 1});
            }
        } while (advance());
        return false;
    }
    void enqueue_new_color(int begin)
    {
        cells_.push_back({begin, begin, -1});
        enqueue(static_cast<int>(cells_.size()) - 1);
    }

    // 弱連結成分ごとに処理する。別成分の組合せを探索中に持ち越さない。
    std::vector<IsomorphismLabels> components(int base, std::vector<int> &vertices)
    {
        std::vector<IsomorphismLabels> result;
        auto explore = [&](int x)
        {
            if (color_[x] >= 0)
            {
                return;
            }
            const auto begin = vertices.size();
            auto visit = [&](int v)
            {
                if (color_[v] < 0)
                {
                    color_[v] = 0;
                    vertices.push_back(v);
                }
            };
            visit(x);
            for (auto i = begin; i < vertices.size(); ++i)
            {
                int v = vertices[i];
                for (int w : out_[v])
                {
                    visit(w);
                }
                if (directed_)
                {
                    for (int w : in_[v])
                    {
                        visit(w);
                    }
                }
            }
            auto part = std::span<int>(vertices).subspan(begin);
            if (!paths_only_)
            {
                std::sort(part.begin(), part.end(),
                          [&](int u, int v)
                          {
                              return key_[u] < key_[v];
                          });
            }
            result.push_back(part);
        };
        if (paths_only_)
        {
            // 無着色の道と閉路。道は端から、有向の道なら始点から見た順序がそのまま対応になる。
            for (int x = base; x < base + n_; ++x)
            {
                if (key_[x][2] < (directed_ ? 1 : 2))
                {
                    explore(x);
                }
            }
        }
        for (int x = base; x < base + n_; ++x)
        {
            explore(x);
        }
        return result;
    }

public:
    GraphIsomorphismSearch(int n, IsomorphismEdges first, IsomorphismEdges second, bool directed,
                           IsomorphismLabels left, IsomorphismLabels right)
        : n_(n), directed_(directed), out_(n, first, second, directed, false), key_(2 * n), mapping_(n),
          balance_(n), order_(2 * n), position_(2 * n), color_(2 * n, -1), counts_(2 * n)
    {
        if (directed)
        {
            in_ = IsomorphismArcs(n, first, second, true, true);
        }
        int degree = 0;
        for (int x = 0; x < 2 * n; ++x)
        {
            int from = static_cast<int>(out_[x].size());
            int to = directed ? static_cast<int>(in_[x].size()) : from;
            int loops = static_cast<int>(std::count(out_[x].begin(), out_[x].end(), x));
            int label = x < n ? isomorphism_color(left, x) : isomorphism_color(right, x - n);
            key_[x] = {label, from, to, loops};
            degree = std::max(degree, std::max(from, to));
        }
        paths_only_ = left.empty() && right.empty() && degree <= (directed ? 1 : 2);
        buckets_.resize(degree + 1);
    }
    std::optional<std::vector<int>> solve(bool allow_split = true)
    {
        std::vector<int> vertices;
        // 成分をspanで持つので、以後の追加で再確保しない。
        vertices.reserve(2 * n_);
        auto left = components(0, vertices);
        auto right = components(n_, vertices);
        if (left.size() != right.size())
        {
            return std::nullopt;
        }
        auto less = [&](IsomorphismLabels a, IsomorphismLabels b)
        {
            if (a.size() != b.size())
            {
                return a.size() < b.size();
            }
            return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                                [&](int u, int v)
                                                {
                                                    return key_[u] < key_[v];
                                                });
        };
        // 長さで先に分ける。長い列どうしの比較は同じ長さの成分数に応じて抑える。
        auto arrange = [&](std::vector<IsomorphismLabels> &parts)
        {
            auto shorter = [](IsomorphismLabels x, IsomorphismLabels y)
            {
                return x.size() < y.size();
            };
            if (!std::is_sorted(parts.begin(), parts.end(), shorter))
            {
                std::sort(parts.begin(), parts.end(), shorter);
            }
            auto it = parts.begin();
            while (it != parts.end())
            {
                auto end = it + 1;
                while (end != parts.end() && it->size() == end->size())
                {
                    ++end;
                }
                if (!std::is_sorted(it, end, less))
                {
                    std::sort(it, end, less);
                }
                it = end;
            }
        };
        arrange(left);
        arrange(right);
        for (std::size_t i = 0; i < left.size(); ++i)
        {
            auto a = left[i];
            std::size_t j = i;
            while (true)
            {
                if (j == right.size() || less(a, right[j]) || less(right[j], a))
                {
                    return std::nullopt;
                }
                if (match_component(a, right[j], allow_split))
                {
                    break;
                }
                ++j;
            }
            std::swap(right[i], right[j]);
        }
        return std::move(mapping_);
    }
};
} // namespace detail

inline std::optional<std::vector<int>> graph_isomorphism(int n, std::span<const std::pair<int, int>> first,
                                                         std::span<const std::pair<int, int>> second,
                                                         bool directed = false,
                                                         std::span<const int> first_colors = {},
                                                         std::span<const int> second_colors = {})
{
    if (n < 0)
    {
        throw std::invalid_argument("graph_isomorphism: negative vertex count");
    }
    detail::check_isomorphism_sizes(n, first.size(), second.size());
    detail::check_isomorphism_graph(n, first, first_colors);
    detail::check_isomorphism_graph(n, second, second_colors);
    if (first.size() != second.size())
    {
        return std::nullopt;
    }
    if (first_colors.size() == second_colors.size() &&
        std::equal(first.begin(), first.end(), second.begin()) &&
        std::equal(first_colors.begin(), first_colors.end(), second_colors.begin()))
    {
        std::vector<int> identity(n);
        for (int i = 0; i < n; ++i)
        {
            identity[i] = i;
        }
        return identity;
    }
    // 疎なグラフでは未対応の頂点を毎回走査するより、色の細分を優先する。
    if (n <= 64 && (n <= 8 || first.size() > static_cast<std::size_t>(n)))
    {
        std::optional<std::vector<int>> result;
        if (detail::SmallGraphIsomorphism{}.decide(n, first, second, directed, first_colors, second_colors,
                                                   result))
        {
            return result;
        }
    }
    return detail::GraphIsomorphismSearch(n, first, second, directed, first_colors, second_colors).solve();
}

inline bool graphs_isomorphic(int n, std::span<const std::pair<int, int>> first,
                              std::span<const std::pair<int, int>> second, bool directed = false,
                              std::span<const int> first_colors = {}, std::span<const int> second_colors = {})
{
    return graph_isomorphism(n, first, second, directed, first_colors, second_colors).has_value();
}

inline bool is_graph_isomorphism(std::span<const int> mapping, std::span<const std::pair<int, int>> first,
                                 std::span<const std::pair<int, int>> second, bool directed = false,
                                 std::span<const int> first_colors = {},
                                 std::span<const int> second_colors = {})
{
    detail::check_isomorphism_sizes(mapping.size(), first.size(), second.size());
    int n = static_cast<int>(mapping.size());
    detail::check_isomorphism_graph(n, first, first_colors);
    detail::check_isomorphism_graph(n, second, second_colors);
    if (first.size() != second.size())
    {
        return false;
    }
    std::vector<int> balance(n);
    for (int x = 0; x < n; ++x)
    {
        int y = mapping[x];
        if (y < 0 || y >= n || balance[y] != 0 ||
            detail::isomorphism_color(first_colors, x) != detail::isomorphism_color(second_colors, y))
        {
            return false;
        }
        balance[y] = 1;
    }
    std::fill(balance.begin(), balance.end(), 0);
    const detail::IsomorphismArcs out(n, first, second, directed, false);
    for (int x = 0; x < n; ++x)
    {
        if (out[x].size() != out[n + mapping[x]].size() ||
            !detail::isomorphism_row(out, n, x, mapping, balance))
        {
            return false;
        }
    }
    return true;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
