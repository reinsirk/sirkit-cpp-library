#define SKIP_RUNTIME_CHECKS
// Verify-SHA256: 51be60f27ffc3159e240fc8d91a8884db6f9067d11fbd18b992dc6ac5ad7ae51
// Verify: https://judge.yosupo.jp/problem/dynamic_tree_subtree_add_subtree_sum
// Submission: https://judge.yosupo.jp/submission/428574

// Library: DataStructure/Euler_Tour_Tree.cpp
// SPDX-License-Identifier: CC0-1.0
// 参考（動的木のEuler Tour表現）: https://doi.org/10.1145/320211.320215
// 参考（splay木）: https://doi.org/10.1145/3828.3835
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/euler_tour_tree.md
//
// API一覧
// EulerTourTree: std::vectorを渡して要素型を推論できる。
// EulerTourTree<T>(n,initial={}): n個の孤立頂点を作る。初期値を省略するとすべて0。O(n+1)時間・領域。
// EulerTourTree<T>(n,initial,edges): 無向の森の辺をpair<int,int>で一括指定。O(n+1)時間・領域。
// size()/component_count(): 頂点数/連結成分数。各O(1)。頂点は[0,n)、空の森も可。
// connected(u,v): 同じ成分か。link(u,v): 別成分なら辺を追加。cut(u,v): 辺があれば削除。
// link/cutは森の辺を変更したときtrue。自己辺や既に連結な頂点をlinkするとfalse。
// get(v)/add(v,delta): 点の値を読む/加算。component_sum(v)/component_add(v,delta): 成分の和/一括加算。
// subtree_sum(v,p)/subtree_add(v,p,delta): 辺(v,p)から見たv側の和/一括加算。辺がなければnullopt/false。
// 更新・照会は再帰を使わず償却O(log(n+1))。一括加算を使う前のgetはO(1)。
// T{}は加法の単位元。加算の順序は任意。d*T(k)はdをk回加えた値。途中結果もTで表せること。
// 操作中のT{}・T(頂点数)の構築、演算、代入は例外を送出しないこと。
// 3n−2をintで表せる範囲。コピーは独立でO(n+1)、移動・swapはO(1)。移動元は空の森。

// SIRKIT_NAMESPACE_V1: 公開APIはsirkit、既存のgeoはsirkit::geo、内部部品はsirkit::detail。
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

// SIRKIT_NAMESPACE_OPEN_V1
namespace sirkit {
#ifndef SIRKIT_EULER_TOUR_TREE_DEFINED
#define SIRKIT_EULER_TOUR_TREE_DEFINED

template <class T = std::int64_t>
class EulerTourTree
{
    // 頂点数はintに収まる。符号なし整数の最上位ビットで、子に未反映の加算を表す。
    static constexpr unsigned kCountMask = std::numeric_limits<int>::max();
    static constexpr unsigned kPending = kCountMask + 1;

    struct Node
    {
        int parent = 0;
        int child[2]{};
        unsigned count = 0;
        T value{}, sum{};
    };

    struct VertexTag
    {
        T value{};
    };

    using Edge = std::pair<int, int>;

    // 各頂点に辺を2本まで記録する。両端の欄が埋まっているときだけ平衡木を使う。
    class DartIndex
    {
        // vectorの要素は値初期化する。隣の頂点番号に1を足して保存し、空きは0で表す。
        struct Slot
        {
            int peer_plus_one, dart;
        };

        struct Incident
        {
            Slot slots[2];
            int degree;
        };

        std::vector<Incident> incident_;
        std::map<Edge, int> extra_;
        std::size_t count_ = 0;

        Slot *find_inline(int u, int v) noexcept
        {
            for (auto &slot : incident_[u].slots)
            {
                if (slot.peer_plus_one == v + 1)
                {
                    return &slot;
                }
            }
            return nullptr;
        }

        bool place(int u, int v, int base) noexcept
        {
            for (auto &slot : incident_[u].slots)
            {
                if (slot.peer_plus_one == 0)
                {
                    slot = {v + 1, base};
                    return true;
                }
            }
            return false;
        }

    public:
        explicit DartIndex(std::size_t vertices = 0)
            : incident_(vertices)
        {
        }

        void swap(DartIndex &other) noexcept
        {
            incident_.swap(other.incident_);
            extra_.swap(other.extra_);
            std::swap(count_, other.count_);
        }

        [[nodiscard]] std::size_t size() const noexcept
        {
            return count_;
        }

        // 初期の森で、探索中に初めて訪れたuとその親vの辺を登録する。
        void insert_parent(int u, int v, int base) noexcept
        {
            incident_[u].slots[0] = {v + 1, base};
            ++count_;
            incident_[u].degree = 1;
            ++incident_[v].degree;
        }

        void insert(int u, int v, int base)
        {
            if (!place(u, v, base) && !place(v, u, base))
            {
                extra_.emplace(std::minmax(u, v), base);
            }
            ++count_;
            ++incident_[u].degree;
            ++incident_[v].degree;
        }

        bool leaf(int v) const noexcept
        {
            return incident_[v].degree == 1;
        }

        int find(int u, int v) noexcept
        {
            if (auto *slot = find_inline(u, v))
            {
                return slot->dart;
            }
            if (auto *slot = find_inline(v, u))
            {
                return slot->dart;
            }
            auto it = extra_.find(std::minmax(u, v));
            return it != extra_.end() ? it->second : 0;
        }

        int erase(int u, int v) noexcept
        {
            auto *slot = find_inline(u, v);
            if (!slot)
            {
                slot = find_inline(v, u);
            }
            int base;
            if (slot)
            {
                base = slot->dart;
                slot->peer_plus_one = 0;
            }
            else
            {
                if (extra_.empty())
                {
                    return 0;
                }
                const auto it = extra_.find(std::minmax(u, v));
                if (it == extra_.end())
                {
                    return 0;
                }
                base = it->second;
                extra_.erase(it);
            }
            --incident_[u].degree;
            --incident_[v].degree;
            --count_;
            return base;
        }
    };

    bool used_lazy_ = false;
    int vertices_ = 0;
    std::vector<Node> nodes_;
    // 頂点は固有の値と加算量を分ける。辺の節点では空いているvalueを加算量に使う。
    std::vector<VertexTag> lazy_;
    DartIndex darts_;
    std::vector<int> available_;
    std::size_t next_dart_ = 1;

    static std::size_t capacity(int n, std::size_t initial_size)
    {
        constexpr auto kMaxIndex = static_cast<std::size_t>(std::numeric_limits<int>::max());
        if (n < 0 || static_cast<std::size_t>(n) > (kMaxIndex + 2) / 3)
        {
            throw std::length_error("EulerTourTree: vertex count exceeds capacity");
        }
        if (initial_size != 0 && initial_size != static_cast<std::size_t>(n))
        {
            throw std::invalid_argument("EulerTourTree: incorrect number of initial values");
        }
        return n == 0 ? 1 : 3 * static_cast<std::size_t>(n) - 1;
    }

    void reserve_work()
    {
        available_.reserve(static_cast<std::size_t>(std::max(vertices_ - 1, 0)));
    }

    void check_vertex([[maybe_unused]] int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (v < 0 || v >= vertices_)
        {
            throw std::out_of_range("EulerTourTree: vertex out of range");
        }
#endif
    }

    void pull(int v)
    {
        auto &node = nodes_[v];
        const auto &left = nodes_[node.child[0]];
        const auto &right = nodes_[node.child[1]];
        node.count = (left.count & kCountMask) + (right.count & kCountMask) + static_cast<unsigned>(v <= vertices_);
        node.sum = left.sum;
        node.sum += node.value;
        node.sum += right.sum;
    }

    void defer_add(int v, const T &delta)
    {
        auto &node = nodes_[v];
        node.value += delta;
        if (v <= vertices_)
        {
            lazy_[v].value += delta;
        }
        node.count |= kPending;
    }

    void apply(int v, const T &delta)
    {
        auto &node = nodes_[v];
        if (node.count != 0)
        {
            node.sum += delta * T(static_cast<int>(node.count & kCountMask));
            defer_add(v, delta);
        }
    }

    template <bool Path = false>
    void push(int v, int down = 0)
    {
        auto &node = nodes_[v];
        if ((node.count & kPending) != 0)
        {
            node.count &= kCountMask;
            auto &delta = v <= vertices_ ? lazy_[v].value : node.value;
            if constexpr (!Path)
            {
                apply(node.child[0], delta);
                apply(node.child[1], delta);
            }
            else
            {
                // 経路上の子downは、この直後に回転して和を更新する。反対側だけ先に和を直す。
                apply(node.child[node.child[0] == down], delta);
                defer_add(down, delta);
            }
            const T identity{};
            delta = identity;
        }
    }

    void promote(int v, int previous)
    {
        // 回転後の根は、この部分木の個数と和をそのまま受け継ぐ。
        const auto &old = nodes_[previous];
        const int above = old.parent;
        auto &node = nodes_[v];
        node.parent = above;
        node.count = old.count;
        node.sum = old.sum;
        if (above != 0)
        {
            auto &top = nodes_[above];
            top.child[top.child[1] == previous] = v;
        }
    }

    void attach(int v, int parent, int side)
    {
        const int middle = std::exchange(nodes_[v].child[side ^ 1], parent);
        nodes_[parent].child[side] = middle;
        nodes_[middle].parent = parent; // 番兵0の親は参照しない。
        nodes_[parent].parent = v;
    }

    template <bool LazyTree>
    void splay_impl(int v, int stop)
    {
        auto &node = nodes_[v];
        if (node.parent == stop)
        {
            if constexpr (LazyTree)
            {
                push(v);
            }
            return;
        }
        // 1回の回転で動く部分木全体の範囲は変わらない。外側の加算は後で伝えられる。
        while (node.parent != stop)
        {
            const int p = node.parent;
            const int g = nodes_[p].parent;
            const int side = nodes_[p].child[1] == v;
            if constexpr (LazyTree)
            {
                if (g != stop)
                {
                    push<true>(g, p);
                }
                push<true>(p, v);
                push(v);
            }
            if (g == stop)
            {
                promote(v, p);
                attach(v, p, side);
                pull(p);
                return;
            }
            const int other = nodes_[g].child[1] == p;
            promote(v, g);
            attach(v, p, side);
            // 同じ向きならgはpの子、逆向きならgはvの子になる。
            attach(side == other ? p : v, g, other);
            pull(g);
            pull(p);
        }
    }

    void splay(int v, int stop = 0)
    {
        if (used_lazy_)
        {
            splay_impl<true>(v, stop);
        }
        else
        {
            splay_impl<false>(v, stop);
        }
    }

    int concatenate(int left, int right)
    {
        if (left == 0 || right == 0)
        {
            return left + right;
        }
        int last = left;
        while (nodes_[last].child[1] != 0)
        {
            last = nodes_[last].child[1];
        }
        splay(last);
        nodes_[last].child[1] = right;
        nodes_[right].parent = last;
        pull(last);
        return last;
    }

    int rotate_front_root(int v)
    {
        const int left = nodes_[v].child[0];
        if (left == 0)
        {
            return v;
        }
        nodes_[left].parent = 0;
        nodes_[v].child[0] = 0;
        pull(v);
        return concatenate(v, left);
    }

    bool connected_nodes(int a, int b)
    {
        if (a == b)
        {
            return true;
        }
        splay(a);
        splay(b);
        return nodes_[a].parent != 0;
    }

    struct Subtree
    {
        int first, second, entry, exit;
    };

    Subtree subtree_nodes(int v, int parent, int base)
    {
        const int entry = base + static_cast<int>(parent > v);
        const int exit = base + static_cast<int>(v > parent);
        if (used_lazy_ || nodes_[entry].parent != 0 || nodes_[exit].parent != entry)
        {
            splay(entry);
            splay(exit, entry);
        }
        // 往路と復路の間を切り出す。配列の末尾をまたぐ場合は二つの部分木に分かれる。
        const auto first = nodes_[exit].child[0];
        const auto second = nodes_[entry].child[1] == exit ? 0 : nodes_[entry].child[1];
        return {first, second, entry, exit};
    }

    int build_tour(std::span<const int> order, int parent)
    {
        const auto middle = order.size() / 2;
        const auto index = order[middle];
        auto &node = nodes_[index];
        node.parent = parent;
        if (middle != 0)
        {
            node.child[0] = build_tour(order.first(middle), index);
            if (order.size() > 2)
            {
                node.child[1] = build_tour(order.subspan(middle + 1), index);
            }
            pull(index);
        }
        return index;
    }

    void build_edges(std::span<const Edge> edges)
    {
        if (edges.empty())
        {
            return;
        }
        if (edges.size() >= static_cast<std::size_t>(vertices_))
        {
            throw std::invalid_argument("EulerTourTree: too many forest edges");
        }
        // 各成分の巡回順を列挙してから、中央の要素を選んで平衡なsplay木を作る。
        struct Arc
        {
            int vertex, next;
        };
        std::vector<int> head(vertices_, -1);
        std::vector<Arc> arcs;
        arcs.reserve(2 * edges.size());
        const auto add = [&](int from, int to)
        {
            const auto index = static_cast<int>(arcs.size());
            arcs.push_back({to, head[from]});
            head[from] = index;
        };
        const auto base = static_cast<int>(next_dart_);
        for (const auto &[u, v] : edges)
        {
            check_vertex(u);
            check_vertex(v);
            // 小さい番号から大きい番号への辺を先に置く。逆向きの添字は下位1ビットだけ違う。
            const auto [a, b] = std::minmax(u, v);
            add(a, b);
            add(b, a);
        }
        next_dart_ += arcs.size();

        std::vector<int> order;
        order.reserve(3 * edges.size() + 1);
        struct Frame
        {
            int next, incoming;
        };
        std::vector<Frame> stack;
        stack.reserve(edges.size() + 1);
        // 隣接リストの先頭をスタックへ移したら、空のリスト(-1)と区別して訪問済みにする。
        constexpr int kSeen = -2;
        for (int root = 0; root < vertices_; ++root)
        {
            if (head[root] < 0)
            {
                continue;
            }
            order.clear();
            order.push_back(root + 1);
            stack.push_back({std::exchange(head[root], kSeen), -1});
            while (!stack.empty())
            {
                auto &frame = stack.back();
                if (frame.next == -1)
                {
                    if (frame.incoming != -1)
                    {
                        order.push_back(base + frame.incoming);
                    }
                    stack.pop_back();
                    continue;
                }
                const int index = frame.next;
                const auto arc = arcs[index];
                frame.next = arc.next;
                if (index == frame.incoming)
                {
                    continue;
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (head[arc.vertex] == kSeen)
                {
                    throw std::invalid_argument("EulerTourTree: the edges must form a forest");
                }
#endif
                order.push_back(base + index);
                order.push_back(arc.vertex + 1);
                const auto opposite = index ^ 1;
                darts_.insert_parent(arc.vertex, arcs[opposite].vertex, base + (index & ~1));
                stack.push_back({std::exchange(head[arc.vertex], kSeen), opposite});
            }
            static_cast<void>(build_tour(order, 0));
        }
    }

public:
    explicit EulerTourTree(int n, std::span<const T> initial = {})
        : vertices_(n), nodes_(capacity(n, initial.size())), lazy_(static_cast<std::size_t>(n) + 1),
          darts_(static_cast<std::size_t>(n)), next_dart_(static_cast<std::size_t>(n) + 1)
    {
        reserve_work();
        for (int v = 0; v < n; ++v)
        {
            auto &node = nodes_[v + 1];
            node.count = 1;
            if (!initial.empty())
            {
                node.value = node.sum = initial[v];
            }
        }
    }

    EulerTourTree(int n, std::span<const T> initial, std::span<const Edge> edges)
        : EulerTourTree(n, initial)
    {
        build_edges(edges);
    }

    EulerTourTree(const EulerTourTree &other)
        : used_lazy_(other.used_lazy_), vertices_(other.vertices_), nodes_(other.nodes_), lazy_(other.lazy_),
          darts_(other.darts_), available_(other.available_), next_dart_(other.next_dart_)
    {
        reserve_work();
    }

    EulerTourTree(EulerTourTree &&other)
    {
        swap(other);
    }

    EulerTourTree &operator=(EulerTourTree other) noexcept
    {
        swap(other);
        return *this;
    }

    void swap(EulerTourTree &other) noexcept
    {
        std::swap(used_lazy_, other.used_lazy_);
        std::swap(vertices_, other.vertices_);
        std::swap(next_dart_, other.next_dart_);
        nodes_.swap(other.nodes_);
        lazy_.swap(other.lazy_);
        darts_.swap(other.darts_);
        available_.swap(other.available_);
    }

    int size() const noexcept
    {
        return vertices_;
    }

    int component_count() const noexcept
    {
        return vertices_ - static_cast<int>(darts_.size());
    }

    bool connected(int u, int v)
    {
        check_vertex(u);
        check_vertex(v);
        return connected_nodes(u + 1, v + 1);
    }

    bool link(int u, int v)
    {
        check_vertex(u);
        check_vertex(v);
        if (connected_nodes(u + 1, v + 1))
        {
            return false;
        }
        const bool new_pair = available_.empty();
        const int base = new_pair ? static_cast<int>(next_dart_) : available_.back();
        darts_.insert(u, v, base);
        if (new_pair)
        {
            next_dart_ += 2;
        }
        else
        {
            available_.pop_back();
        }

        if (nodes_[v + 1].child[0] != 0 && (nodes_[u + 1].count & kCountMask) < (nodes_[v + 1].count & kCountMask))
        {
            std::swap(u, v);
        }
        const int outward = base + static_cast<int>(u > v);
        const int inward = base + static_cast<int>(v > u);
        // 第1成分の並びは保ち、uの直後に往路・第2成分・復路を挿し込む。
        const int first = u + 1;
        const int second = rotate_front_root(v + 1);
        const int after = nodes_[first].child[1];
        nodes_[first].child[1] = outward;
        nodes_[outward].parent = first;
        nodes_[outward].child[1] = inward;
        nodes_[inward].parent = outward;
        nodes_[inward].child[0] = second;
        nodes_[second].parent = inward;
        nodes_[inward].child[1] = after;
        if (after != 0)
        {
            nodes_[after].parent = inward;
        }
        pull(inward);
        pull(outward);
        pull(first);
        return true;
    }

    bool cut(int u, int v)
    {
        check_vertex(u);
        check_vertex(v);
        if (darts_.size() == 0)
        {
            return false;
        }
        const auto outgoing = darts_.erase(u, v);
        if (outgoing == 0)
        {
            return false;
        }
        const auto incoming = outgoing + 1;
        splay(outgoing);
        splay(incoming, outgoing);
        const auto &out = nodes_[outgoing];
        const auto &in = nodes_[incoming];
        const bool in_right = out.child[1] == incoming;
        const auto between = in.child[in_right ? 0 : 1];
        const auto left = in_right ? out.child[0] : in.child[0];
        const auto right = in_right ? in.child[1] : out.child[1];
        nodes_[between].parent = 0;
        nodes_[left].parent = 0;
        nodes_[right].parent = 0;
        concatenate(left, right);
        nodes_[outgoing] = Node{};
        nodes_[incoming] = Node{};
        available_.push_back(outgoing);
        return true;
    }

    T get(int v)
    {
        check_vertex(v);
        if (used_lazy_)
        {
            splay(v + 1);
        }
        return nodes_[v + 1].value;
    }

    void add(int v, const T &delta)
    {
        check_vertex(v);
        splay(v + 1);
        nodes_[v + 1].value += delta;
        pull(v + 1);
    }

    T component_sum(int v)
    {
        check_vertex(v);
        if (nodes_[v + 1].parent != 0)
        {
            splay(v + 1);
        }
        return nodes_[v + 1].sum;
    }

    void component_add(int v, const T &delta)
    {
        check_vertex(v);
        splay(v + 1);
        used_lazy_ = true;
        apply(v + 1, delta);
    }

    std::optional<T> subtree_sum(int v, int parent)
    {
        check_vertex(v);
        check_vertex(parent);
        const auto base = darts_.find(v, parent);
        if (base == 0)
        {
            return std::nullopt;
        }
        if (darts_.leaf(v))
        {
            return get(v);
        }
        if (darts_.leaf(parent))
        {
            // 葉の印を根へ移せば、その葉以外の頂点は左右の部分木に分かれる。
            const int root = parent + 1;
            splay(root);
            const auto &node = nodes_[root];
            T result = nodes_[node.child[0]].sum;
            result += nodes_[node.child[1]].sum;
            return result;
        }
        const auto part = subtree_nodes(v, parent, base);
        T result = nodes_[part.first].sum;
        result += nodes_[part.second].sum;
        return result;
    }

    bool subtree_add(int v, int parent, const T &delta)
    {
        check_vertex(v);
        check_vertex(parent);
        const auto base = darts_.find(v, parent);
        if (base == 0)
        {
            return false;
        }
        if (darts_.leaf(v))
        {
            add(v, delta);
            return true;
        }
        if (darts_.leaf(parent))
        {
            const int root = parent + 1;
            splay(root);
            const auto &node = nodes_[root];
            used_lazy_ = true;
            apply(node.child[0], delta);
            apply(node.child[1], delta);
            pull(root);
            return true;
        }
        const auto part = subtree_nodes(v, parent, base);
        used_lazy_ = true;
        apply(part.first, delta);
        apply(part.second, delta);
        pull(part.exit);
        pull(part.entry);
        return true;
    }
};

template <class T, class Allocator>
EulerTourTree(int, const std::vector<T, Allocator> &)
    -> EulerTourTree<T>;

template <class T, class Allocator>
EulerTourTree(int, const std::vector<T, Allocator> &, std::span<const std::pair<int, int>>)
    -> EulerTourTree<T>;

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


#include <cstdint>
#include <vector>

int main()
{
    int n, q;
    verify_in >> n >> q;
    std::vector<std::int64_t> initial(n);
    for (auto &value : initial)
    {
        verify_in >> value;
    }
    EulerTourTree<> forest(n, initial);
    for (int i = 1; i < n; ++i)
    {
        int u, v;
        verify_in >> u >> v;
        static_cast<void>(forest.link(u, v));
    }
    for (int i = 0; i < q; ++i)
    {
        int type;
        verify_in >> type;
        if (type == 0)
        {
            int u, v, w, x;
            verify_in >> u >> v >> w >> x;
            static_cast<void>(forest.cut(u, v));
            static_cast<void>(forest.link(w, x));
        }
        else if (type == 1)
        {
            int v, p;
            std::int64_t delta = 0;
            verify_in >> v >> p >> delta;
            static_cast<void>(forest.subtree_add(v, p, delta));
        }
        else
        {
            int v, p;
            verify_in >> v >> p;
            verify_out << *forest.subtree_sum(v, p) << '\n';
        }
    }
}
