// SPDX-License-Identifier: CC0-1.0
// 生成版: コンパイラ共通用。
// 生成元: DataStructure/Euler_Tour_Tree.cpp
// 参考（動的木のEuler Tour表現）: https://doi.org/10.1145/320211.320215
// 参考（splay木）: https://doi.org/10.1145/3828.3835
// ドキュメント: https://github.com/reinsirk/sirkit-cpp-library/blob/main/Document/euler_tour_tree.md
//
// API一覧
// EulerTourTree: std::vectorを渡して要素型を推論できる。
// EulerTourTree<T>(n,initial={}): n個の孤立頂点を作る。初期値を省略するとすべて0。O(n+1)時間・領域。
// EulerTourTree<T>(n,initial,edges): 初期の森も指定できる。辺はpair<int,int>。O(n+m log(n+1))時間・O(n+1)領域。
// size()/component_count(): 頂点数/連結成分数。各O(1)。頂点は[0,n)、空の森も可。
// connected(u,v): 同じ成分か。link(u,v): 別成分なら辺を追加。cut(u,v): 辺があれば削除。
// link/cutは森の辺を変更したときtrue。自己辺や既に連結な頂点をlinkするとfalse。
// get(v)/add(v,delta): 点の値を読む/加算。component_sum(v)/component_add(v,delta): 成分の和/一括加算。
// subtree_sum(v,p)/subtree_add(v,p,delta): 辺(v,p)から見たv側の和/一括加算。辺がなければnullopt/false。
// 更新・照会は償却O(log(n+1))、再帰なし。照会も内部のsplayを行う。
// T{}は加法の単位元。可換な+=とT(頂点数)との乗算を用い、途中結果もTで表現できること。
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
    struct Node
    {
        int parent = 0;
        int child[2]{};
        int count = 0;
        T value{}, sum{};
    };

    struct Lazy
    {
        T value{};
        bool pending = false;
    };

    using Edge = std::pair<int, int>;

    // 多くの辺は片方の頂点の枠に収まる。両端の枠が埋まっていれば平衡木に置く。
    class DartIndex
    {
        struct Slot
        {
            int peer = 0, dart = 0;
        };
        std::vector<Slot> incident_;
        std::map<Edge, int> extra_;
        std::size_t count_ = 0;

        Slot *find_inline(int u, int v) noexcept
        {
            auto &slot = incident_[u];
            return slot.dart != 0 && slot.peer == v ? &slot : nullptr;
        }


    public:
        explicit DartIndex(std::size_t vertices = 0) : incident_(vertices)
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

        void insert(int u, int v, int base)
        {
            if (incident_[u].dart == 0)
            {
                incident_[u] = {v, base};
            }
            else if (incident_[v].dart == 0)
            {
                incident_[v] = {u, base};
            }
            else
            {
                extra_.emplace(std::minmax(u, v), base);
            }
            ++count_;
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
            if (slot)
            {
                const auto base = std::exchange(slot->dart, 0);
                --count_;
                return base;
            }
            const auto it = extra_.find(std::minmax(u, v));
            if (it == extra_.end())
            {
                return 0;
            }
            const auto base = it->second;
            extra_.erase(it);
            --count_;
            return base;
        }
    };


    bool used_lazy_ = false;
    int vertices_ = 0;
    std::vector<Node> nodes_;
    // 遅延操作でだけ読む値は、常にたどる子・親・部分木の和と別に持つ。
    std::vector<Lazy> lazy_;
    DartIndex darts_;
    std::vector<int> available_, ancestors_;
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
        ancestors_.reserve(nodes_.size());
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
        node.count = left.count + right.count + static_cast<int>(v <= vertices_);
        node.sum = left.sum;
        node.sum += node.value;
        node.sum += right.sum;
    }

    void apply(int v, const T &delta)
    {
        auto &node = nodes_[v];
        if (node.count == 0)
        {
            return;
        }
        node.sum += delta * T(node.count);
        if (v <= vertices_)
        {
            node.value += delta;
        }
        lazy_[v].value += delta;
        lazy_[v].pending = true;
    }

    void push(int v)
    {
        auto &node = nodes_[v];
        auto &tag = lazy_[v];
        if (tag.pending)
        {
            apply(node.child[0], tag.value);
            apply(node.child[1], tag.value);
            tag = Lazy{};
        }
    }

    void rotate(int v)
    {
        const int parent = nodes_[v].parent;
        const int grand = nodes_[parent].parent;
        const int side = nodes_[parent].child[1] == v;
        const int middle = nodes_[v].child[side ^ 1];
        if (grand != 0)
        {
            nodes_[grand].child[nodes_[grand].child[1] == parent] = v;
        }
        nodes_[v].parent = grand;
        nodes_[parent].child[side] = middle;
        if (middle != 0)
        {
            nodes_[middle].parent = parent;
        }
        nodes_[v].child[side ^ 1] = parent;
        nodes_[parent].parent = v;
    }

    void rotate_pair(int v, int p, int g)
    {
        auto &node = nodes_[v];
        auto &parent = nodes_[p];
        auto &grand = nodes_[g];
        const int parent_side = parent.child[1] == v;
        const int grand_side = grand.child[1] == p;
        const int upper = grand.parent;
        if (upper != 0)
        {
            auto &above = nodes_[upper];
            above.child[above.child[1] == g] = v;
        }
        node.parent = upper;

        // 番兵の親は探索に使わない。移る部分木が空でも同じ手順で付け替える。
        if (parent_side == grand_side)
        {
            const int nearer = parent.child[grand_side ^ 1];
            const int farther = node.child[grand_side ^ 1];
            grand.child[grand_side] = nearer;
            nodes_[nearer].parent = g;
            parent.child[grand_side] = farther;
            nodes_[farther].parent = p;
            parent.child[grand_side ^ 1] = g;
            grand.parent = p;
            node.child[grand_side ^ 1] = p;
            parent.parent = v;
        }
        else
        {
            const int towards_parent = node.child[grand_side];
            const int towards_grand = node.child[parent_side];
            parent.child[parent_side] = towards_parent;
            nodes_[towards_parent].parent = p;
            grand.child[grand_side] = towards_grand;
            nodes_[towards_grand].parent = g;
            node.child[grand_side] = p;
            node.child[parent_side] = g;
            grand.parent = parent.parent = v;
        }
    }

    void splay(int v, int stop = 0)
    {
        if (used_lazy_)
        {
            ancestors_.clear();
            for (int at = v; at != stop; at = nodes_[at].parent)
            {
                ancestors_.push_back(at);
            }
            for (auto it = ancestors_.rbegin(); it != ancestors_.rend(); ++it)
            {
                push(*it);
            }
        }
        while (nodes_[v].parent != stop)
        {
            const int parent = nodes_[v].parent, grand = nodes_[parent].parent;
            if (grand == stop)
            {
                rotate(v);
                pull(parent);
            }
            else
            {
                rotate_pair(v, parent, grand);
                pull(grand);
                pull(parent);
            }
        }
        pull(v);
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

    Subtree subtree_nodes(int v, int parent)
    {
        const auto base = darts_.find(v, parent);
        if (base == 0)
        {
            return {};
        }
        const int entry = base + static_cast<int>(parent > v);
        const int exit = base + static_cast<int>(v > parent);
        splay(entry);
        splay(exit, entry);
        // 往路と復路の間を切り出す。配列の末尾をまたぐ場合は二つの部分木に分かれる。
        const auto first = nodes_[exit].child[0];
        const auto second = nodes_[entry].child[1] == exit ? 0 : nodes_[entry].child[1];
        return {first, second, entry, exit};
    }

    int build_tour(std::span<const int> order, int parent)
    {
        if (order.empty())
        {
            return 0;
        }
        const auto middle = order.size() / 2;
        const auto index = order[middle];
        auto &node = nodes_[index];
        node.parent = parent;
        node.child[0] = build_tour(order.first(middle), index);
        node.child[1] = build_tour(order.subspan(middle + 1), index);
        pull(index);
        return index;
    }

    void build_edges(std::span<const Edge> edges)
    {
        if (!edges.empty() && edges.size() >= static_cast<std::size_t>(vertices_))
        {
            throw std::invalid_argument("EulerTourTree: too many forest edges");
        }
        // 各成分の巡回順を列挙してから、中央の要素を選んで平衡なsplay木を作る。
        struct Arc
        {
            int vertex, dart, next;
        };
        std::vector<int> head(vertices_, -1);
        std::vector<Arc> arcs;
        arcs.reserve(2 * edges.size());
        const auto add = [&](int from, int to, int dart)
        {
            const auto index = static_cast<int>(arcs.size());
            arcs.push_back({to, dart, head[from]});
            head[from] = index;
        };
        const auto base = static_cast<int>(next_dart_);
        for (const auto &[u, v] : edges)
        {
            check_vertex(u);
            check_vertex(v);
            const auto dart = static_cast<int>(next_dart_);
            next_dart_ += 2;
            darts_.insert(u, v, dart);
            add(u, v, dart + static_cast<int>(u > v));
            add(v, u, dart + static_cast<int>(v > u));
        }

        std::vector<int> order;
        order.reserve(3 * edges.size() + 1);
        struct Frame
        {
            int next, incoming;
        };
        std::vector<Frame> stack;
        std::vector<bool> visited(vertices_);
        for (int root = 0; root < vertices_; ++root)
        {
            if (head[root] == -1 || visited[root])
            {
                continue;
            }
            order.clear();
            order.push_back(root + 1);
            visited[root] = true;
            stack.push_back({head[root], 0});
            while (!stack.empty())
            {
                auto &frame = stack.back();
                if (frame.next == -1)
                {
                    if (frame.incoming != 0)
                    {
                        order.push_back(frame.incoming);
                    }
                    stack.pop_back();
                    continue;
                }
                const auto arc = arcs[frame.next];
                frame.next = arc.next;
                if (arc.dart == frame.incoming)
                {
                    continue;
                }
#ifndef SKIP_RUNTIME_CHECKS
                if (visited[arc.vertex])
                {
                    throw std::invalid_argument("EulerTourTree: the edges must form a forest");
                }
#endif
                visited[arc.vertex] = true;
                order.push_back(arc.dart);
                order.push_back(arc.vertex + 1);
                const auto opposite = base + ((arc.dart - base) ^ 1);
                stack.push_back({head[arc.vertex], opposite});
            }
            static_cast<void>(build_tour(order, 0));
        }
    }

public:
    explicit EulerTourTree(int n, std::span<const T> initial = {})
        : vertices_(n), nodes_(capacity(n, initial.size())), lazy_(nodes_.size()),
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
        ancestors_.swap(other.ancestors_);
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

        if (nodes_[v + 1].child[0] != 0 && nodes_[u + 1].count < nodes_[v + 1].count)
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
        if (used_lazy_)
        {
            lazy_[outgoing] = Lazy{};
            lazy_[incoming] = Lazy{};
        }
        available_.push_back(outgoing);
        return true;
    }

    T get(int v)
    {
        check_vertex(v);
        splay(v + 1);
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
        splay(v + 1);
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
        const auto part = subtree_nodes(v, parent);
        if (part.entry == 0)
        {
            return std::nullopt;
        }
        T result = nodes_[part.first].sum;
        result += nodes_[part.second].sum;
        return result;
    }

    bool subtree_add(int v, int parent, const T &delta)
    {
        check_vertex(v);
        check_vertex(parent);
        const auto part = subtree_nodes(v, parent);
        if (part.entry == 0)
        {
            return false;
        }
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
