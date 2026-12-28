#define SKIP_RUNTIME_CHECKS
// Profile: Variants/Clang; online judgement is recorded separately.
// Verify: https://yukicoder.me/problems/no/3193

// Library: Graph/Virtual_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Virtual_Tree.cpp
// 参考（Auxiliary Treeの性質）: https://atcoder.jp/contests/abc340/editorial/9249
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/virtual_tree.md
//
// API一覧
// VirtualTree(n, edges, root=0): 頂点[0,n)の無向木を前処理する。O(n)時間・領域。n=0も可。
// build(terminals): 指定頂点とそれらのLCAだけの木を、親が先の順に返す。指定が空なら空を返す。
// 指定の順序は自由。重複を含む指定数kに対し、固定長整数でO(k+1)時間・追加領域。
// Node{vertex, parent, distance, terminal}: 元の頂点番号、返り値中の親の添字、親までの辺数、指定頂点かどうか。
// 根ではparent=-1、distance=0。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_VIRTUAL_TREE_DEFINED
#define SIRKIT_VIRTUAL_TREE_DEFINED

class VirtualTree
{
public:
    struct Node
    {
        int vertex;
        int parent;
        int distance;
        bool terminal;
    };

    VirtualTree(int n, std::span<const std::pair<int, int>> edges, int root = 0)
    {
        if (n < 0)
        {
            throw std::length_error("VirtualTree: negative vertex count");
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (n == 0)
        {
            if (root != 0 || !edges.empty())
            {
                throw std::invalid_argument("VirtualTree: invalid empty tree");
            }
        }
        else if (root < 0 || root >= n || edges.size() != static_cast<std::size_t>(n - 1))
        {
            throw std::invalid_argument("VirtualTree: invalid root or edge count");
        }
#endif
        if (n == 0)
        {
            return;
        }

        traverse(n, edges, root);
        // 完全なブロックだけで最小値の表を作る。段数は kBits 以下。
        const auto blocks = visits_.size() / kBits;
        minima_.resize(blocks * std::bit_width(blocks));
        for (std::size_t i = 0; i < blocks; ++i)
        {
            minima_[i] = block_minimum(i * kBits, (i + 1) * kBits - 1);
        }
        std::size_t offset = 0;
        for (std::size_t span = 2; span <= blocks; span *= 2)
        {
            for (std::size_t i = 0; i + span <= blocks; ++i)
            {
                minima_[offset + blocks + i] = std::min(minima_[offset + i], minima_[offset + i + span / 2]);
            }
            offset += blocks;
        }
    }

    [[nodiscard]] std::vector<Node> build(std::span<const int> terminals) const
    {
        if (terminals.empty())
        {
            return {};
        }
        return build_nonempty(terminals);
    }

private:
    static constexpr std::size_t kSmall = 32;
    static constexpr int kBits = std::numeric_limits<unsigned>::digits;
    static constexpr unsigned kOutside = 1U << (kBits - 1);
    static constexpr int kDigitBits = 6;
    static constexpr unsigned kRadix = 1U << kDigitBits;
    static constexpr unsigned kMask = kRadix - 1;

    struct Visit
    {
        int vertex, depth;
        // 同じブロックの祖先を示すビット集合。祖先は自分より前なので最上位ビットは空く。
        // 親がブロックの外なら、最上位ビットを立てて残りに親の行きがけ番号を持つ。
        unsigned ancestors;
    };
    std::vector<Visit> visits_;
    std::vector<int> order_, minima_;

    void traverse(int n, std::span<const std::pair<int, int>> edges, int root)
    {
        const auto size = static_cast<std::size_t>(n);
        // 隣接頂点を書き込むと begin[v + 1] が頂点 v の区間の終端になる。
        std::vector<unsigned> begin(size + 2);
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n || u == v)
            {
                throw std::invalid_argument("VirtualTree: invalid edge");
            }
#endif
            ++begin[static_cast<std::size_t>(u) + 2];
            ++begin[static_cast<std::size_t>(v) + 2];
        }
        for (std::size_t i = 2; i < begin.size(); ++i)
        {
            begin[i] += begin[i - 1];
        }
        auto adjacent = std::make_unique_for_overwrite<int[]>(begin.back());
        for (const auto &[u, v] : edges)
        {
            adjacent[begin[u + 1]++] = v;
            adjacent[begin[v + 1]++] = u;
        }

        // 配列の先頭に訪問済みの頂点を並べ、末尾を DFS のスタックに使う。
        // スタックにある間は order_ に親の番号を入れ、訪問時に自分の番号に置き換える。
        visits_.resize(size);
        order_.assign(size, -1);
        order_[root] = 0;
        std::size_t top = size;
        visits_[--top].vertex = root;
        int count = 0;
        while (top < size)
        {
            const int v = visits_[top++].vertex;
            const int p = order_[v];
            const int depth = count == 0 ? 0 : visits_[p].depth + 1;
            unsigned ancestors = kOutside | static_cast<unsigned>(p);
            if (count != 0 && p / kBits == count / kBits)
            {
                const auto previous = visits_[p].ancestors;
                ancestors = (previous & kOutside ? 0U : previous) | (1U << (p % kBits));
            }
            visits_[count] = {v, depth, ancestors};
            order_[v] = count;
            const int parent = visits_[p].vertex;
            for (unsigned i = begin[v]; i != begin[v + 1]; ++i)
            {
                const int to = adjacent[i];
                if (to == parent)
                {
                    continue;
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (order_[to] != -1)
                {
                    throw std::invalid_argument("VirtualTree: cycle");
                }
#endif
                order_[to] = count;
                visits_[--top].vertex = to;
            }
            ++count;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (count != n)
        {
            throw std::invalid_argument("VirtualTree: disconnected tree");
        }
#endif
    }

    std::vector<Node> build_nonempty(std::span<const int> terminals) const
    {
        // 少数の指定がすべて同じなら、頂点番号の検査も一度で済む。
        if (terminals.size() == 1 ||
            (terminals.size() <= kSmall && terminals.front() == terminals.back() &&
             std::all_of(terminals.begin() + 1, terminals.end() - 1, [&](int v) { return v == terminals.front(); })))
        {
            const int v = terminals.front();
#ifndef SKIP_RUNTIME_CHECKS
            if (static_cast<unsigned>(v) >= order_.size())
            {
                throw std::out_of_range("VirtualTree: terminal vertex");
            }
#endif
            return {{v, -1, 0, true}};
        }
#ifndef SKIP_RUNTIME_CHECKS
        // 頂点数は int の範囲なので、負の番号は unsigned に変換すると必ず範囲外になる。
        unsigned largest = 0;
        for (const int v : terminals)
        {
            largest = std::max(largest, static_cast<unsigned>(v));
        }
        if (largest >= order_.size())
        {
            throw std::out_of_range("VirtualTree: terminal vertex");
        }
#endif
        if (terminals.size() == 2)
        {
            int a = order_[terminals[0]], b = order_[terminals[1]];
            if (b < a)
            {
                std::swap(a, b);
            }
            const int p = lca(a, b);
            const auto &first = visits_[a], &second = visits_[b], &ancestor = visits_[p];
            const Node last{second.vertex, 0, second.depth - ancestor.depth, true};
            if (p == a)
            {
                return {{first.vertex, -1, 0, true}, last};
            }
            return {{ancestor.vertex, -1, 0, false}, {first.vertex, 0, first.depth - ancestor.depth, true}, last};
        }
        if (terminals.size() <= kSmall)
        {
            std::array<int, kSmall> storage;
            int *keys = storage.data(), *last = keys + terminals.size();
            std::transform(terminals.begin(), terminals.end(), keys, [&](int v) { return order_[v]; });
            last = std::unique(keys, last);
            std::sort(keys, last);
            return compress({keys, std::unique(keys, last)});
        }
        // 全頂点を表すビット集合を指定数に比例する語数で走査できる。
        if (terminals.size() >= visits_.size() / kBits)
        {
            return build_dense(terminals);
        }
        // 頂点番号が単調増加または単調減少なら、行きがけ番号にも重複はない。
        const auto not_strict = [](int a, int b) { return a >= b; };
        if (std::adjacent_find(terminals.begin(), terminals.end(), not_strict) == terminals.end() ||
            std::adjacent_find(terminals.rbegin(), terminals.rend(), not_strict) == terminals.rend())
        {
            return build_sparse<true>(terminals);
        }
        return build_sparse<false>(terminals);
    }

    template<bool Distinct>
    std::vector<Node> build_sparse(std::span<const int> terminals) const
    {
        std::vector<int> keys;
        keys.reserve(terminals.size());
        unsigned variation = 0;
        const int initial = order_[terminals.front()];
        if constexpr (Distinct)
        {
            keys.resize(terminals.size());
            for (std::size_t i = 0; i < terminals.size(); ++i)
            {
                const int key = order_[terminals[i]];
                keys[i] = key;
                variation |= static_cast<unsigned>(initial ^ key);
            }
        }
        else
        {
            // 同じ番号の繰り返しを減らすため、表を最大 3 か所だけ調べる。
            // 番号全体が一致したときだけ省く。残った重複は整列後に除く。
            std::array<int, kRadix> recent;
            recent.fill(-1);
            for (const int v : terminals)
            {
                const int key = order_[v];
                const unsigned hash = static_cast<unsigned>(key) * static_cast<unsigned>(0x9e3779b9U);
                unsigned slot = hash >> (kBits - kDigitBits);
                const unsigned step = (hash >> (kBits - 2 * kDigitBits)) | 1U;
                for (int trial = 0; trial < 2 && recent[slot] != -1 && recent[slot] != key; ++trial)
                {
                    slot = (slot + step) & kMask;
                }
                if (recent[slot] == key)
                {
                    continue;
                }
                recent[slot] = key;
                keys.push_back(key);
                variation |= static_cast<unsigned>(initial ^ key);
            }
        }
        if (keys.size() <= kSmall)
        {
            std::sort(keys.begin(), keys.end());
        }
        else if (!std::is_sorted(keys.begin(), keys.end()))
        {
            if (std::is_sorted(keys.rbegin(), keys.rend()))
            {
                std::reverse(keys.begin(), keys.end());
            }
            else
            {
                radix_sort<Distinct>(keys, variation);
            }
        }
        if constexpr (Distinct)
        {
            return compress(keys);
        }
        else
        {
            return compress({keys.begin(), std::unique(keys.begin(), keys.end())});
        }
    }

    std::vector<Node> build_all() const
    {
        std::vector<Node> result;
        result.reserve(visits_.size());
        result.push_back({visits_.front().vertex, -1, 0, true});
        for (std::size_t i = 1; i < visits_.size(); ++i)
        {
            const auto mask = visits_[i].ancestors;
            const int parent = mask & kOutside ? static_cast<int>(mask ^ kOutside)
                                              : static_cast<int>(i - i % kBits + std::bit_width(mask) - 1);
            result.push_back({visits_[i].vertex, parent, 1, true});
        }
        return result;
    }

    int block_minimum(std::size_t left, std::size_t right) const noexcept
    {
        // [left, right] 内の親の最小番号は、left より前にある right の最も深い祖先の番号。
        // left が 0 なら、根の親を根自身とみなして 0 を返す。
        const auto mask = visits_[right].ancestors;
        if (mask & kOutside)
        {
            return static_cast<int>(mask ^ kOutside);
        }
        const auto earlier = mask & ((1U << (left % kBits)) - 1);
        const auto base = right - right % kBits;
        if (earlier)
        {
            return static_cast<int>(base + std::bit_width(earlier) - 1);
        }
        // ブロック内で最も浅い祖先に、その親の番号を記録してある。
        return static_cast<int>(visits_[base + std::countr_zero(mask)].ancestors ^ kOutside);
    }

    int lca(int a, int b) const noexcept
    {
        // a < b。行きがけ順で a の直後から b までに LCA の子が必ず現れる。
        const std::size_t left = a + 1, right = b;
        const auto lo = left / kBits, hi = right / kBits;
        if (lo == hi)
        {
            return block_minimum(left, right);
        }
        int p = block_minimum(hi * kBits, right);
        if (hi - lo > 1)
        {
            const auto level = std::bit_width(hi - lo - 1) - 1;
            const auto offset = level * (visits_.size() / kBits);
            const auto span = std::size_t{1} << level;
            p = std::min(p, std::min(minima_[offset + lo + 1], minima_[offset + hi - span]));
        }
        // 左端のブロックの末尾を x とすると p = LCA(x, b)。p <= a なら、
        // p の部分木は a も含む。p > a なら、左端の区間の最小値は a 以下なのでそちらだけで決まる。
        return p <= a ? p : block_minimum(left, (lo + 1) * kBits - 1);
    }

    template<bool Distinct>
    static void radix_sort(std::vector<int> &keys, unsigned variation)
    {
        // 番号が異なる最下位ビットから順に、安定な数え上げソートを行う。
        std::vector<int> temp;
        while (variation != 0)
        {
            const int shift = std::countr_zero(variation);
            variation &= ~(kMask << shift);
            std::array<unsigned, kRadix> bucket{};
            const auto digit = [shift](int v) { return (static_cast<unsigned>(v) >> shift) & kMask; };
            if constexpr (Distinct)
            {
                for (const int v : keys)
                {
                    ++bucket[digit(v)];
                }
            }
            else
            {
                std::array<int, kRadix> last;
                last.fill(-1);
                std::size_t kept = 0;
                for (const int v : keys)
                {
                    const auto idx = digit(v);
                    if (last[idx] == v)
                    {
                        continue;
                    }
                    last[idx] = v;
                    keys[kept++] = v;
                    ++bucket[idx];
                }
                keys.resize(kept);
                if (keys.size() <= kSmall)
                {
                    std::sort(keys.begin(), keys.end());
                    return;
                }
            }
            temp.resize(keys.size());
            unsigned pos = 0;
            for (auto &count : bucket)
            {
                const auto old = count;
                count = pos;
                pos += old;
            }
            for (const int v : keys)
            {
                temp[bucket[digit(v)]++] = v;
            }
            keys.swap(temp);
        }
    }

    std::vector<Node> build_dense(std::span<const int> terminals) const
    {
        // 末尾に同じ頂点が並ぶと、同じ語への読み書きが直列になる。そのうち一つだけを残す。
        while (terminals.size() > 1 && terminals[terminals.size() - 2] == terminals.back())
        {
            terminals = terminals.first(terminals.size() - 1);
        }
        const auto words = (visits_.size() + kBits - 1) / kBits;
        auto seen = std::make_unique<unsigned[]>(words);
        for (const int v : terminals)
        {
            const int i = order_[v];
            seen[i / kBits] |= 1U << (i % kBits);
        }
        std::size_t size = 0;
        for (const unsigned bits : std::span(seen.get(), words))
        {
            size += std::popcount(bits);
        }
        if (size == visits_.size())
        {
            seen.reset();
            return build_all();
        }
        auto scratch = std::make_unique_for_overwrite<int[]>(size);
        int *keys = scratch.get(), *end = keys;
        for (std::size_t i = 0; i < words; ++i)
        {
            for (unsigned bits = seen[i]; bits != 0; bits &= bits - 1)
            {
                *end++ = static_cast<int>(i * kBits + std::countr_zero(bits));
            }
        }
        seen.reset();
        return compress({keys, end});
    }

    std::vector<Node> compress(std::span<const int> selected) const
    {
        const auto size = selected.size();
        // 行きがけ順で深さは一度に高々 1 増える。番号の差だけ増えた区間はすべて親子の列。
        if (selected.back() - selected.front() == visits_[selected.back()].depth - visits_[selected.front()].depth)
        {
            std::vector<Node> result;
            result.reserve(size);
            int previous = selected.front();
            for (const int v : selected)
            {
                result.push_back({visits_[v].vertex, static_cast<int>(result.size()) - 1, v - previous, true});
                previous = v;
            }
            return result;
        }
        std::array<int, 2 * kSmall> local;
        std::unique_ptr<int[]> allocated;
        int *parents = local.data();
        if (size > kSmall)
        {
            allocated = std::make_unique_for_overwrite<int[]>(2 * size);
            parents = allocated.get();
        }
        // parents[i] は隣り合う指定頂点の LCA。joins の前方に保留中の祖先を積み、
        // 位置が決まったものから後方に書く。両方合わせても size - 1 個以下。
        int *joins = parents + size;
        std::size_t pending = 0, begin = size;
        // 番兵を添字 0 に置く。各反復の開始時点で保留分と確定分は計 size - 2 個以下。
        joins[0] = -1;
        for (std::size_t i = size - 1; i != 0; --i)
        {
            const int p = lca(selected[i - 1], selected[i]);
            parents[i] = p;
            while (joins[pending] > p)
            {
                joins[--begin] = joins[pending--];
            }
            // 直前の同じ祖先はまとめる。p が指定頂点なら追加しない。
            pending -= joins[pending] == p;
            joins[pending + 1] = p;
            pending += p != selected[i - 1];
        }
        while (pending != 0)
        {
            joins[--begin] = joins[pending--];
        }
        // 追加する祖先と指定頂点を番号順に合わせる。親へ戻るときは各辺を高々 1 回通る。
        std::vector<Node> result(size + (size - begin));
        int written = 0;
        int parent = -1;
        for (std::size_t i = 0; i < size; ++i)
        {
            int depth = 0;
            if (i != 0)
            {
                const auto &ancestor = visits_[parents[i]];
                while (result[parent].vertex != ancestor.vertex)
                {
                    parent = result[parent].parent;
                }
                depth = ancestor.depth;
            }
            const auto put = [&](int v, bool terminal)
            {
                const auto &cur = visits_[v];
                result[written] = {cur.vertex, parent, parent < 0 ? 0 : cur.depth - depth, terminal};
                parent = written++;
                depth = cur.depth;
            };
            while (begin < size && joins[begin] < selected[i])
            {
                put(joins[begin++], false);
            }
            put(selected[i], true);
        }
        return result;
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


// Library: Graph/Centroid_Decomposition.cpp
// SPDX-License-Identifier: CC0-1.0
// 生成版: Clang用。
// 生成元: Graph/Centroid_Decomposition.cpp
// 数学的参考: https://nyaannyaan.github.io/library/tree/centroid-decomposition.hpp.html
// 参考: https://ei1333.github.io/library/graph/tree/centroid-decomposition.hpp.html
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/centroid_decomposition.md
//
// API一覧
// Graph: vector<vector<int>>。頂点0..n-1の単純無向木。n=0も扱う。入力は変更・保持しない。
// CentroidDecomposition()/CentroidDecomposition(graph,store_distances=true): 空/重心分解を構築。
// build(graph,store_distances=true): 再構築、失敗時は元の結果を維持。時間O(n log(n+1))。
// 距離を保存する場合は領域O(n log(n+1))、省く場合はO(n)。全探索を反復で行う。
// size()/empty()/root()/stores_distances(): 頂点数/空か/重心木の根（空なら-1）/距離保存の有無、O(1)。
// parent(v)/depth(v)/component_size(v): 重心木の親（根は-1）/深さ/除去時の成分サイズ、O(1)。
// parents()/depths()/order(): 親配列/深さ配列/親が先に現れる重心列へのconst参照、O(1)。
// Ancestor{int vertex; int distance;}: 祖先重心と元の木における辺数距離。
// ancestors(v): 重心木の根からvまでのAncestor列へのconst参照、O(1)。距離保存時だけ使う。
// distance(u,v): 元の木の距離をint64_tで返す、O(log(n+1))。距離保存が前提。
// centroid_tree(): 重心木の無向隣接リストを所有値で返す、O(n)。
// clear()/swap(other): 空にする/交換する。clearは格納要素数に比例、swapはO(1)。
// コピーは独立。move元は空。build/clear/代入により、以前の配列参照は無効となる。
// SKIP_RUNTIME_CHECKSで頂点・距離保存・初回の探索に組み込んだ木の入力検査を除く。
// 入力検査のためだけの全辺走査はしない。頂点数の表現上限は省略しない。


// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>


// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_UNWEIGHTED_GRAPH_DEFINED
#define SIRKIT_UNWEIGHTED_GRAPH_DEFINED
using Graph = std::vector<std::vector<int>>;
#endif

#ifndef SIRKIT_CENTROID_DECOMPOSITION_DEFINED
#define SIRKIT_CENTROID_DECOMPOSITION_DEFINED
namespace /*SIRKIT_NS_REWRITE_V1:D:cmVpbnNpcms6OmRldGFpbA==*/detail/*SIRKIT_NS_REWRITE_END_V1*/ {
inline void CheckCentroidVertexCount(std::size_t vertices) {
    if (vertices > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        throw std::length_error("CentroidDecomposition vertex count");
}
}
class CentroidDecomposition {
public:
    struct Ancestor {
        int vertex;
        int distance;
        friend bool operator==(const Ancestor&, const Ancestor&) = default;
    };
private:
    int root_ = -1;
    bool stores_distances_ = false;
    std::vector<int> parent_, depth_, component_size_, order_;
    std::vector<std::vector<Ancestor>> ancestors_;

    void check_vertex(int vertex) const {
#ifndef SKIP_RUNTIME_CHECKS
        if (vertex < 0 || static_cast<std::size_t>(vertex) >= size())
            throw std::out_of_range("CentroidDecomposition vertex");
#else
        static_cast<void>(vertex);
#endif
    }
    void check_distances() const {
#ifndef SKIP_RUNTIME_CHECKS
        if (!stores_distances_) throw std::logic_error("CentroidDecomposition distances not stored");
#endif
    }
    void initialize(const Graph& graph, bool store_distances) {
        const auto n = graph.size();
        /*SIRKIT_NS_REWRITE_V1:R:cmVpbnNpcms6OmRldGFpbA==*/::sirkit::detail/*SIRKIT_NS_REWRITE_END_V1*/::CheckCentroidVertexCount(n);
        stores_distances_ = store_distances;
        parent_.assign(n, -1); depth_.resize(n); component_size_.resize(n); order_.reserve(n);
        if (store_distances) ancestors_.resize(n);
        if (n == 0) return;
        std::vector<unsigned char> removed(n);
        std::vector<int> traversal_parent(n, -2), subtree(n), component;
        std::vector<std::pair<int,int>> pending{{0,-1}};
        struct Visit { int vertex, parent, distance; };
        std::vector<Visit> visits;
        component.reserve(n);
        while (!pending.empty()) {
            const auto [start, above] = pending.back(); pending.pop_back();
#ifndef SKIP_RUNTIME_CHECKS
            const bool validate = above == -1;
#endif
            component.clear(); component.push_back(start);
            traversal_parent[static_cast<std::size_t>(start)] = -1;
            for (std::size_t i = 0; i < component.size(); ++i) {
                const int vertex = component[i];
                subtree[static_cast<std::size_t>(vertex)] = 1;
#ifndef SKIP_RUNTIME_CHECKS
                std::size_t parent_edges = 0;
#endif
                for (const int to : graph[static_cast<std::size_t>(vertex)]) {
#ifndef SKIP_RUNTIME_CHECKS
                    if (validate && (to < 0 || static_cast<std::size_t>(to) >= n || to == vertex))
                        throw std::invalid_argument("CentroidDecomposition tree edge");
#endif
                    if (to == traversal_parent[static_cast<std::size_t>(vertex)]) {
#ifndef SKIP_RUNTIME_CHECKS
                        if (validate) ++parent_edges;
#endif
                        continue;
                    }
                    if (removed[static_cast<std::size_t>(to)]) continue;
#ifndef SKIP_RUNTIME_CHECKS
                    if (validate && traversal_parent[static_cast<std::size_t>(to)] != -2)
                        throw std::invalid_argument("CentroidDecomposition input is not a tree");
#endif
                    traversal_parent[static_cast<std::size_t>(to)] = vertex;
                    component.push_back(to);
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (validate && vertex != start && parent_edges != 1)
                    throw std::invalid_argument("CentroidDecomposition asymmetric tree");
#endif
            }
#ifndef SKIP_RUNTIME_CHECKS
            if (validate && component.size() != n)
                throw std::invalid_argument("CentroidDecomposition disconnected tree");
#endif
            for (auto it = component.rbegin(); it != component.rend(); ++it) {
                const int above_vertex = traversal_parent[static_cast<std::size_t>(*it)];
                if (above_vertex != -1)
                    subtree[static_cast<std::size_t>(above_vertex)] += subtree[static_cast<std::size_t>(*it)];
            }
            const int count = static_cast<int>(component.size());
            int centroid = start;
            for (;;) {
                int next = -1;
                for (const int to : graph[static_cast<std::size_t>(centroid)]) {
                    if (!removed[static_cast<std::size_t>(to)] &&
                        traversal_parent[static_cast<std::size_t>(to)] == centroid &&
                        subtree[static_cast<std::size_t>(to)] > count / 2) { next = to; break; }
                }
                if (next == -1) break;
                centroid = next;
            }
            parent_[static_cast<std::size_t>(centroid)] = above;
            depth_[static_cast<std::size_t>(centroid)] = above == -1 ? 0 : depth_[static_cast<std::size_t>(above)] + 1;
            component_size_[static_cast<std::size_t>(centroid)] = count;
            order_.push_back(centroid);
            if (above == -1) root_ = centroid;
            if (store_distances) {
                visits.clear(); visits.push_back({centroid, -1, 0});
                for (std::size_t i = 0; i < visits.size(); ++i) {
                    const auto [vertex, from, distance] = visits[i];
                    ancestors_[static_cast<std::size_t>(vertex)].push_back({centroid, distance});
                    for (const int to : graph[static_cast<std::size_t>(vertex)])
                        if (to != from && !removed[static_cast<std::size_t>(to)])
                            visits.push_back({to, vertex, distance + 1});
                }
            }
            removed[static_cast<std::size_t>(centroid)] = 1;
            for (const int to : graph[static_cast<std::size_t>(centroid)])
                if (!removed[static_cast<std::size_t>(to)]) pending.emplace_back(to, centroid);
        }
    }
public:
    CentroidDecomposition() = default;
    explicit CentroidDecomposition(const Graph& graph, bool store_distances = true) { initialize(graph, store_distances); }
    CentroidDecomposition(const CentroidDecomposition&) = default;
    CentroidDecomposition& operator=(const CentroidDecomposition& other) {
        if (this != &other) { CentroidDecomposition next(other); swap(next); }
        return *this;
    }
    CentroidDecomposition(CentroidDecomposition&& other) noexcept { swap(other); }
    CentroidDecomposition& operator=(CentroidDecomposition&& other) noexcept {
        CentroidDecomposition next(std::move(other)); swap(next); return *this;
    }
    void swap(CentroidDecomposition& other) noexcept {
        std::swap(root_, other.root_); std::swap(stores_distances_, other.stores_distances_);
        parent_.swap(other.parent_); depth_.swap(other.depth_); component_size_.swap(other.component_size_);
        order_.swap(other.order_); ancestors_.swap(other.ancestors_);
    }
    friend void swap(CentroidDecomposition& a, CentroidDecomposition& b) noexcept { a.swap(b); }
    void build(const Graph& graph, bool store_distances = true) {
        CentroidDecomposition next(graph, store_distances); swap(next);
    }
    void clear() noexcept {
        root_ = -1; stores_distances_ = false;
        parent_.clear(); depth_.clear(); component_size_.clear(); order_.clear(); ancestors_.clear();
    }
    std::size_t size() const noexcept { return parent_.size(); }
    bool empty() const noexcept { return parent_.empty(); }
    int root() const noexcept { return root_; }
    bool stores_distances() const noexcept { return stores_distances_; }
    int parent(int vertex) const { check_vertex(vertex); return parent_[static_cast<std::size_t>(vertex)]; }
    int depth(int vertex) const { check_vertex(vertex); return depth_[static_cast<std::size_t>(vertex)]; }
    int component_size(int vertex) const { check_vertex(vertex); return component_size_[static_cast<std::size_t>(vertex)]; }
    const std::vector<int>& parents() const noexcept { return parent_; }
    const std::vector<int>& depths() const noexcept { return depth_; }
    const std::vector<int>& order() const noexcept { return order_; }
    const std::vector<Ancestor>& ancestors(int vertex) const {
        check_vertex(vertex); check_distances(); return ancestors_[static_cast<std::size_t>(vertex)];
    }
    std::int64_t distance(int u, int v) const {
        const auto& a = ancestors(u); const auto& b = ancestors(v);
        std::size_t i = 0;
        while (i < a.size() && i < b.size() && a[i].vertex == b[i].vertex) ++i;
        return static_cast<std::int64_t>(a[i - 1].distance) + b[i - 1].distance;
    }
    Graph centroid_tree() const {
        Graph result(size());
        for (std::size_t vertex = 0; vertex < size(); ++vertex) {
            const int above = parent_[vertex];
            if (above != -1) {
                result[vertex].push_back(above);
                result[static_cast<std::size_t>(above)].push_back(static_cast<int>(vertex));
            }
        }
        return result;
    }
};
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1


namespace sirkit {}
using namespace sirkit;

// SPDX-License-Identifier: CC0-1.0
// Verify I/O: Verify/current/common/fast_io.hpp
// SPDX-License-Identifier: CC0-1.0
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef SIRKIT_VERIFY_FAST_IO_DEFINED
#define SIRKIT_VERIFY_FAST_IO_DEFINED

// VerifyInput(file=stdin): 非所有のFILEから読む。別の入力方式と混用しない。
// >> 整数: 64bit以下の十進整数を読む。検査省略時は値域内の正しい入力を前提とする。
// >> char/string: 空白を飛ばし、1文字／空白までの文字列を読む。
// >> 浮動小数点: 十進文字列を変換する。通常のCロケールで使う。
// bool / !: 直前までの読み取りが成功しているか／失敗したかを返す。
class VerifyInput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<unsigned char, buffer_size + 1> buffer_;
    std::size_t position_ = 0, size_ = 0;
    bool good_ = true;

    int peek() {
        if (position_ == size_) {
            size_ = std::fread(buffer_.data(), 1, buffer_size, file_);
            buffer_[size_] = 0; // 補充後の末尾は常に数字でない番兵。
            position_ = 0;
            if (size_ == 0) return EOF;
        }
        return buffer_[position_];
    }

    int skip_space() {
        int c;
        while ((c = peek()) != EOF && c <= ' ') ++position_;
        if (c == EOF) good_ = false;
        return c;
    }

public:
    explicit VerifyInput(std::FILE* file = stdin) : file_(file) {}
    VerifyInput(const VerifyInput&) = delete;
    VerifyInput& operator=(const VerifyInput&) = delete;

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyInput& operator>>(T& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        bool negative = false;
        if (c == '-' || c == '+') {
            negative = c == '-';
            ++position_;
            c = peek();
        }
        if (c == EOF) {
            good_ = false;
            return *this;
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (c < '0' || c > '9') {
            good_ = false;
            return *this;
        }
        // 先頭の0を除けば、20桁以下の末尾直前の値はuint64_tに収まる。
        while (c == '0') {
            ++position_;
            c = peek();
        }
        std::uint64_t previous = 0;
        unsigned last_digit = 0;
        std::size_t digits = 0;
#endif
        std::uint64_t value = 0;
#ifdef SKIP_RUNTIME_CHECKS
        // バッファ末尾の番兵で内側の範囲判定を省き、数字が境界をまたぐときだけ補充する。
        for (;;) {
            const unsigned char* first = buffer_.data() + position_;
            const unsigned char* cursor = first;
            while (static_cast<unsigned>(*cursor - '0') < 10) {
                value = value * 10 + static_cast<unsigned>(*cursor - '0');
                ++cursor;
            }
            position_ += static_cast<std::size_t>(cursor - first);
            if (position_ != size_) break;
            c = peek();
            if (c == EOF) break;
        }
#else
        while (c >= '0' && c <= '9') {
            previous = value;
            last_digit = static_cast<unsigned>(c - '0');
            if (digits <= 20) ++digits;
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++position_;
            c = peek();
        }
#endif
#ifndef SKIP_RUNTIME_CHECKS
        constexpr auto maximum = std::numeric_limits<std::uint64_t>::max();
        if ((c != EOF && c > ' ') || digits > 20
            || (digits == 20 && (previous > maximum / 10
                || (previous == maximum / 10 && last_digit > maximum % 10)))) {
            good_ = false;
            return *this;
        }
        std::uint64_t limit = static_cast<std::uint64_t>(std::numeric_limits<T>::max());
        if constexpr (std::is_signed_v<T>) limit += negative;
        else if (negative && value != 0) good_ = false;
        if (value > limit) good_ = false;
        if (!good_) return *this;
#endif
        if constexpr (std::is_signed_v<T>) {
            constexpr std::uint64_t minimum_magnitude =
                static_cast<std::uint64_t>(std::numeric_limits<T>::max()) + 1;
            // -(最小値)は評価せず、絶対値が最大値+1のときだけ最小値を使う。
            result = negative
                ? (value == minimum_magnitude ? std::numeric_limits<T>::min()
                                  : static_cast<T>(-static_cast<T>(value)))
                : static_cast<T>(value);
        } else result = static_cast<T>(value);
        return *this;
    }

    VerifyInput& operator>>(char& result) {
        if (!good_) return *this;
        const int c = skip_space();
        if (c != EOF) {
            result = static_cast<char>(c);
            ++position_;
        }
        return *this;
    }

    VerifyInput& operator>>(std::string& result) {
        if (!good_) return *this;
        int c = skip_space();
        if (c == EOF) return *this;
        result.clear();
        for (;;) {
            const std::size_t first = position_;
            while (position_ < size_ && buffer_[position_] > ' ') ++position_;
            result.append(reinterpret_cast<const char*>(buffer_.data() + first), position_ - first);
            if (position_ != size_ || peek() == EOF) break;
        }
        return *this;
    }

    template<class T> requires std::is_floating_point_v<T>
    VerifyInput& operator>>(T& result) {
        std::string token;
        *this >> token;
        if (!good_) return *this;
#ifndef SKIP_RUNTIME_CHECKS
        char* end = nullptr;
        const long double value = std::strtold(token.c_str(), &end);
        if (end != token.c_str() + token.size()) good_ = false;
        else result = static_cast<T>(value);
#else
        result = static_cast<T>(std::strtold(token.c_str(), nullptr));
#endif
        return *this;
    }
};

// VerifyOutput(file=stdout): 非所有のFILEへ書く。破棄時にflushし、FILEは閉じない。
// << 整数/char/文字列/浮動小数点: 値を出力する。整数は64bit以下に対応する。
// fixed(digits): 浮動小数点を小数点以下digits桁で出力する（digits>=0）。
// flush(): バッファの内容をFILEへ渡す。bool / !で書き込み失敗を確認できる。
class VerifyOutput {
    static constexpr std::size_t buffer_size = 1 << 17;
    std::FILE* file_;
    std::array<char, buffer_size> buffer_;
    std::size_t size_ = 0;
    int precision_ = 6;
    bool fixed_ = false, good_ = true;

    void write(std::string_view text) {
        while (!text.empty() && good_) {
            if (size_ == buffer_.size()) flush();
            const auto count = std::min(text.size(), buffer_.size() - size_);
            std::memcpy(buffer_.data() + size_, text.data(), count);
            size_ += count;
            text.remove_prefix(count);
        }
    }

public:
    explicit VerifyOutput(std::FILE* file = stdout) : file_(file) {}
    VerifyOutput(const VerifyOutput&) = delete;
    VerifyOutput& operator=(const VerifyOutput&) = delete;
    ~VerifyOutput() { flush(); }

    explicit operator bool() const noexcept { return good_; }
    bool operator!() const noexcept { return !good_; }

    VerifyOutput& fixed(int digits) {
        if (digits < 0) throw std::invalid_argument("negative output precision");
        fixed_ = true;
        precision_ = digits;
        return *this;
    }

    void flush() noexcept {
        std::size_t written = 0;
        while (written < size_ && good_) {
            const auto count = std::fwrite(buffer_.data() + written, 1, size_ - written, file_);
            if (count == 0) good_ = false;
            written += count;
        }
        size_ = 0;
    }

    template<class T>
        requires (std::is_integral_v<T> && sizeof(T) <= sizeof(std::uint64_t)
                  && !std::is_same_v<T, char>)
    VerifyOutput& operator<<(T value) {
        if constexpr (std::is_same_v<T, bool>) return *this << static_cast<char>('0' + value);
        else {
            constexpr std::size_t capacity = std::numeric_limits<std::uint64_t>::digits10 + 3;
            if (buffer_.size() - size_ < capacity) flush();
            if (!good_) return *this;
            const auto end = std::to_chars(buffer_.data() + size_, buffer_.data() + size_ + capacity, value).ptr;
            size_ = static_cast<std::size_t>(end - buffer_.data());
            return *this;
        }
    }

    VerifyOutput& operator<<(char value) {
        if (size_ == buffer_.size()) flush();
        if (good_) buffer_[size_++] = value;
        return *this;
    }

    VerifyOutput& operator<<(std::string_view value) { write(value); return *this; }
    VerifyOutput& operator<<(const std::string& value) { write(value); return *this; }
    VerifyOutput& operator<<(const char* value) { write(value); return *this; }

    template<class T> requires std::is_floating_point_v<T>
    VerifyOutput& operator<<(T value) {
        char local[128];
        const char* format = fixed_ ? "%.*Lf" : "%.*Lg";
        const int count = std::snprintf(local, sizeof(local), format, precision_,
                                        static_cast<long double>(value));
        if (count < 0) good_ = false;
        else if (static_cast<std::size_t>(count) < sizeof(local))
            write(std::string_view(local, static_cast<std::size_t>(count)));
        else {
            std::vector<char> text(static_cast<std::size_t>(count) + 1);
            std::snprintf(text.data(), text.size(), format, precision_, static_cast<long double>(value));
            write(std::string_view(text.data(), static_cast<std::size_t>(count)));
        }
        return *this;
    }
};

inline VerifyInput verify_in;
inline VerifyOutput verify_out;
#endif


#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

int main()
{
    int n;
    verify_in >> n;
    sirkit::Graph first(n);
    for (int i = 1; i < n; ++i)
    {
        int u, v;
        verify_in >> u >> v;
        --u;
        --v;
        first[u].push_back(v);
        first[v].push_back(u);
    }
    std::vector<std::pair<int, int>> edges(n - 1);
    for (auto &[u, v] : edges)
    {
        verify_in >> u >> v;
        --u;
        --v;
    }
    const sirkit::VirtualTree second(n, edges);
    const sirkit::CentroidDecomposition decomposition(first);
    std::vector<std::vector<std::pair<int, int>>> all(n), exclude(n);
    for (int v = 0; v < n; ++v)
    {
        const auto &path = decomposition.ancestors(v);
        for (std::size_t i = 0; i < path.size(); ++i)
        {
            all[path[i].vertex].emplace_back(v, path[i].distance);
            if (i > 0)
            {
                exclude[path[i].vertex].emplace_back(v, path[i - 1].distance);
            }
        }
    }

    std::vector<int> terminals, counts, weight(n);
    std::vector<std::uint64_t> sums;
    const auto contribution = [&](const std::vector<std::pair<int, int>> &group) -> std::uint64_t {
        if (group.size() < 2)
        {
            return 0;
        }
        terminals.clear();
        std::uint64_t total_sum = 0;
        const int total_count = static_cast<int>(group.size());
        for (const auto &[v, w] : group)
        {
            terminals.push_back(v);
            weight[v] = w;
            total_sum += static_cast<std::uint64_t>(w);
        }
        const auto nodes = second.build(terminals);
        counts.assign(nodes.size(), 0);
        sums.assign(nodes.size(), 0);
        std::uint64_t result = 0;
        for (std::size_t i = nodes.size() - 1; i > 0; --i)
        {
            const auto &[v, parent, distance, terminal] = nodes[i];
            if (terminal)
            {
                ++counts[i];
                sums[i] += static_cast<std::uint64_t>(weight[v]);
            }
            const auto near = static_cast<std::uint64_t>(counts[i]);
            const auto far = static_cast<std::uint64_t>(total_count - counts[i]);
            result += static_cast<std::uint64_t>(distance) * (sums[i] * far + (total_sum - sums[i]) * near);
            counts[parent] += counts[i];
            sums[parent] += sums[i];
        }
        return result;
    };
    std::uint64_t answer = 0;
    for (int v = 0; v < n; ++v)
    {
        answer += contribution(all[v]) - contribution(exclude[v]);
    }
    verify_out << answer * 2 << '\n';
}
