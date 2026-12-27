#ifndef SIRKIT_GOMORY_HU_TREE_DEFINED
#define SIRKIT_GOMORY_HU_TREE_DEFINED

struct GomoryHuEdge
{
    int from, to;
    std::int64_t weight = 1;
};

struct GomoryHuCut
{
    std::int64_t value;
    int edge_id;
};

class GomoryHuTree
{
    struct Arc
    {
        int to;
        std::int64_t capacity;
    };
    struct Jump
    {
        int ancestor, edge_id;
    };

    std::vector<GomoryHuEdge> edges_;
    std::vector<int> depth_, order_, first_, count_;
    std::vector<std::vector<Jump>> up_;

    void swap(GomoryHuTree &other) noexcept
    {
        edges_.swap(other.edges_);
        depth_.swap(other.depth_);
        order_.swap(other.order_);
        first_.swap(other.first_);
        count_.swap(other.count_);
        up_.swap(other.up_);
    }

#ifndef SKIP_RUNTIME_CHECKS
    static void check_vertex(int v, int n)
    {
        if (v < 0 || v >= n)
        {
            throw std::out_of_range("GomoryHuTree: vertex out of range");
        }
    }
#endif

    static std::int64_t checked_sum(std::int64_t a, std::int64_t b)
    {
        if (a > std::numeric_limits<std::int64_t>::max() - b)
        {
            throw std::overflow_error("GomoryHuTree: minimum cut exceeds INT64_MAX");
        }
        return a + b;
    }

    void solve_cycle(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices)
    {
        // 閉路を一周し、最も軽い辺を除く。
        std::vector<GomoryHuEdge> cycle;
        cycle.reserve(vertices.size());
        int u = vertices.front();
        Arc arc = adjacency[u][0];
        do
        {
            const int v = arc.to;
            cycle.push_back({u, v, arc.capacity});
            arc = adjacency[v][adjacency[v][0].to == u];
            u = v;
        } while (u != vertices.front());
        const auto lightest = std::ranges::min_element(cycle, {}, &GomoryHuEdge::weight);
        for (auto it = cycle.begin(); it != cycle.end(); ++it)
        {
            if (it == lightest)
            {
                continue;
            }
            auto [child, parent, weight] = *it;
            if (it < lightest)
            {
                std::swap(child, parent);
            }
            edges_[child - 1] = {child, parent, checked_sum(weight, lightest->weight)};
        }
    }

    void solve_component(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                         const std::vector<int> &local, std::size_t arcs)
    {
        const int k = static_cast<int>(vertices.size());
        MaxFlowGraph<std::uint64_t> network(k);
        const auto m = arcs / 2;
        network.reserve_edges(m);
        std::vector<std::int64_t> capacities;
        capacities.reserve(m);
        // 同じ両端を結ぶ辺は、次数2の鎖を縮約した後でまとめて登録する。
        std::vector<int> last(k, -1);
        for (int i = 0; i < k; ++i)
        {
            const int first = static_cast<int>(capacities.size());
            for (const auto &[v, capacity] : adjacency[vertices[i]])
            {
                if (i < local[v])
                {
                    auto &id = last[local[v]];
                    if (id < first)
                    {
                        id = network.add_edge(i, local[v], 0);
                        capacities.push_back(capacity);
                    }
                    else
                    {
                        capacities[id] = checked_sum(capacities[id], capacity);
                    }
                }
            }
        }

        std::vector<int> parent(k);
        std::vector<std::int64_t> weight(k);
        for (int s = 1; s < k; ++s)
        {
            // 容量cの無向辺を残余容量(c,c)の1組で表す。記録上の流量cを実流量0とする。
            // 両向きの和2cはuint64_tに収まる。各回は初期状態からの増分だけを使う。
            for (int id = 0; id < static_cast<int>(capacities.size()); ++id)
            {
                const auto c = static_cast<std::uint64_t>(capacities[id]);
                network.change_edge(id, 2 * c, c);
            }
            const int t = parent[s];
            constexpr auto kOverflow = std::uint64_t{1} << 63;
            const auto flow = network.flow(s, t, kOverflow);
            if (flow == kOverflow)
            {
                throw std::overflow_error("GomoryHuTree: minimum cut exceeds INT64_MAX");
            }
            const auto side = network.min_cut(s);
            // 処理済みの子も枝ごと移し、木の各辺が表す分割まで最小カットにする。
            for (int v = 1; v < k; ++v)
            {
                if (v != s && parent[v] == t && side[v])
                {
                    parent[v] = s;
                }
            }
            if (side[parent[t]])
            {
                parent[s] = parent[t];
                parent[t] = s;
                weight[s] = weight[t];
                weight[t] = static_cast<std::int64_t>(flow);
            }
            else
            {
                weight[s] = static_cast<std::int64_t>(flow);
            }
        }
        for (int v = 1; v < k; ++v)
        {
            const int child = vertices[v];
            edges_[child - 1] = {child, vertices[parent[v]], weight[v]};
        }
    }

    struct Removed
    {
        int vertex;
        Arc left, right;
    };

    void restore(Removed step)
    {
        auto [x, a, b] = step;
        const auto child = [&](int u, int v)
        {
            return u != 0 && edges_[u - 1].to == v;
        };
        if (child(b.to, a.to))
        {
            std::swap(a, b);
        }
        const auto w = std::min(a.capacity, b.capacity);
        if (child(a.to, b.to))
        {
            const auto other = edges_[a.to - 1].weight - w;
            if (other < w)
            {
                // 縮約辺以外を安く切れる場合、木のこの辺を2本に戻す。
                edges_[a.to - 1] = {a.to, x, checked_sum(a.capacity, other)};
                edges_[x - 1] = {x, b.to, checked_sum(b.capacity, other)};
                return;
            }
        }
        // 既存の分割では軽い方の辺を切れるように、重い方の端点に葉を付ける。
        edges_[x - 1] = {x, a.capacity > b.capacity ? a.to : b.to, checked_sum(a.capacity, b.capacity)};
    }

    void solve_block(std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                     std::vector<int> &local, std::size_t arcs)
    {
        // 点二重連結で閉路でなければ、次数2の鎖は異なる2頂点を結ぶ。入口は残す。
        const int root = vertices.front();
        const auto interior = [&](int v)
        {
            return v != root && adjacency[v].size() == 2;
        };
        const auto count = std::ranges::count_if(vertices, interior);
        if (count == 0)
        {
            solve_component(adjacency, vertices, local, arcs);
            return;
        }
        std::vector<int> core;
        core.reserve(vertices.size() - count);
        std::vector<Removed> removed;
        removed.reserve(count);
        for (const int u : vertices)
        {
            if (interior(u))
            {
                continue;
            }
            local[u] = static_cast<int>(core.size());
            core.push_back(u);
            for (auto &arc : adjacency[u])
            {
                int previous = u;
                while (interior(arc.to))
                {
                    const int x = arc.to;
                    const auto next = adjacency[x][adjacency[x][0].to == previous];
                    // 各鎖を両側からたどり、復元手順は片側からだけ記録する。
                    if (local[x] >= 0)
                    {
                        removed.push_back({x, {u, arc.capacity}, next});
                        local[x] = -1;
                    }
                    previous = x;
                    arc = {next.to, std::min(arc.capacity, next.capacity)};
                }
            }
        }
        solve_component(adjacency, core, local, arcs - 2 * removed.size());
        for (auto it = removed.rbegin(); it != removed.rend(); ++it)
        {
            restore(*it);
            local[it->vertex] = 0;
        }
    }

    void solve_pair(const std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices)
    {
        // この2頂点を分けるときは、その間の平行辺をすべて切る。
        const int child = vertices[1];
        std::int64_t weight = 0;
        for (const auto &arc : adjacency[child])
        {
            weight = checked_sum(weight, arc.capacity);
        }
        edges_[child - 1] = {child, vertices[0], weight};
    }

    void split_component(std::vector<std::vector<Arc>> &adjacency, const std::vector<int> &vertices,
                         std::vector<int> &local, std::size_t arcs)
    {
        if (vertices.size() == 2)
        {
            solve_pair(adjacency, vertices);
            return;
        }
        if (arcs == 2 * vertices.size() && std::ranges::all_of(vertices, [&](int v)
                                                              {
                                                                  return adjacency[v].size() == 2;
                                                              }))
        {
            solve_cycle(adjacency, vertices);
            return;
        }
        // 小さい成分では分解の準備を省く。
        constexpr int kSplitThreshold = 32;
        const int k = static_cast<int>(vertices.size());
        if (k < kSplitThreshold)
        {
            solve_component(adjacency, vertices, local, arcs);
            return;
        }

        UndirectedLowLink low(k);
        low.reserve_edges(arcs / 2);
        std::vector<std::int64_t> capacities;
        capacities.reserve(arcs / 2);
        for (const int u : vertices)
        {
            for (const auto &arc : adjacency[u])
            {
                if (u < arc.to)
                {
                    low.add_edge(local[u], local[arc.to]);
                    capacities.push_back(arc.capacity);
                }
            }
        }
        low.build(true);
        const auto &blocks = low.biconnected_edge_components();
        if (blocks.size() == 1)
        {
            solve_block(adjacency, vertices, local, arcs);
            return;
        }

        // 関節点は複数のブロックに属する。元の隣接列の領域を使い、今解く辺だけを登録する。
        for (const int u : vertices)
        {
            adjacency[u].clear();
        }
        std::vector<int> block;
        for (const auto &ids : blocks)
        {
            if (ids.size() == 1)
            {
                // 橋は幅優先探索で記録した親辺をそのまま使う。
                continue;
            }
            int entry = k;
            block.clear();
            for (const auto id : ids)
            {
                const auto [i, j] = low.edge(id);
                entry = std::min(entry, std::min(i, j));
                const int u = vertices[i], v = vertices[j];
                if (adjacency[u].empty())
                {
                    block.push_back(u);
                }
                if (adjacency[v].empty())
                {
                    block.push_back(v);
                }
                adjacency[u].push_back({v, capacities[id]});
                adjacency[v].push_back({u, capacities[id]});
            }
            // 幅優先順で最初の頂点を根にすれば、親側のブロックが決めた辺を上書きしない。
            std::iter_swap(block.begin(), std::ranges::find(block, vertices[entry]));
            if (block.size() == 2)
            {
                solve_pair(adjacency, block);
            }
            else if (block.size() == ids.size())
            {
                solve_cycle(adjacency, block);
            }
            else
            {
                for (int i = 0; i < static_cast<int>(block.size()); ++i)
                {
                    local[block[i]] = i;
                }
                solve_block(adjacency, block, local, 2 * ids.size());
            }
            for (const int u : block)
            {
                adjacency[u].clear();
            }
        }
    }

    void build_edges(int n, std::span<const GomoryHuEdge> edges)
    {
        std::vector<std::vector<Arc>> adjacency(n);
        for (const auto &[u, v, capacity] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            check_vertex(u, n);
            check_vertex(v, n);
            if (capacity < 0)
            {
                throw std::invalid_argument("GomoryHuTree: negative capacity");
            }
#endif
            if (u != v && capacity != 0)
            {
                adjacency[u].push_back({v, capacity});
                adjacency[v].push_back({u, capacity});
            }
        }

        edges_.resize(n - 1);
        std::vector<int> local(n, -1), vertices;
        for (int root = 0; root < n; ++root)
        {
            if (local[root] >= 0)
            {
                continue;
            }
            if (root != 0)
            {
                edges_[root - 1] = {root, 0, 0};
            }
            vertices.clear();
            vertices.push_back(root);
            local[root] = 0;
            std::size_t arcs = 0;
            for (std::size_t i = 0; i < vertices.size(); ++i)
            {
                const int u = vertices[i];
                arcs += adjacency[u].size();
                for (const auto &[v, capacity] : adjacency[u])
                {
                    if (local[v] == -1)
                    {
                        local[v] = static_cast<int>(vertices.size());
                        vertices.push_back(v);
                        edges_[v - 1] = {v, u, capacity};
                    }
                }
            }
            // 木の成分では入力辺がそのまま最小カットを表す。
            if (arcs != 2 * (vertices.size() - 1))
            {
                split_component(adjacency, vertices, local, arcs);
            }
        }
    }

    int lighter(int a, int b) const noexcept
    {
        if (a < 0)
        {
            return b;
        }
        if (b < 0)
        {
            return a;
        }
        if (edges_[a].weight == edges_[b].weight)
        {
            return std::min(a, b);
        }
        return edges_[a].weight < edges_[b].weight ? a : b;
    }

    void build_index(int n)
    {
        std::vector<int> head(n, -1), next(n), stack{0};
        for (const auto &[u, v, weight] : edges_)
        {
            next[u] = head[v];
            head[v] = u;
        }
        // 行きがけ順で各部分木は連続するので、分割の片側をコピーせずに返せる。
        order_.reserve(n);
        first_.resize(n);
        depth_.resize(n);
        count_.assign(n, 1);
        int height = 0;
        while (!stack.empty())
        {
            const int v = stack.back();
            stack.pop_back();
            first_[v] = static_cast<int>(order_.size());
            order_.push_back(v);
            for (int u = head[v]; u >= 0; u = next[u])
            {
                stack.push_back(u);
                depth_[u] = depth_[v] + 1;
                height = std::max(height, depth_[u]);
            }
        }
        for (int i = n - 1; i > 0; --i)
        {
            const int v = order_[i];
            count_[edges_[v - 1].to] += count_[v];
        }

        const int levels = std::bit_width(static_cast<unsigned>(height));
        up_.reserve(levels);
        for (int d = 0; d < levels; ++d)
        {
            auto &row = up_.emplace_back(n);
            row[0] = {0, -1};
            for (int v = 1; v < n; ++v)
            {
                if (d == 0)
                {
                    row[v] = {edges_[v - 1].to, v - 1};
                }
                else
                {
                    const auto first = up_[d - 1][v];
                    const auto second = up_[d - 1][first.ancestor];
                    row[v] = {second.ancestor, lighter(first.edge_id, second.edge_id)};
                }
            }
        }
    }

public:
    GomoryHuTree(int n, std::span<const GomoryHuEdge> edges)
    {
        if (n < 0)
        {
            throw std::length_error("GomoryHuTree: negative vertex count");
        }
        if (n > 0)
        {
            build_edges(n, edges);
            build_index(n);
        }
#ifndef SKIP_RUNTIME_CHECKS
        else if (!edges.empty())
        {
            throw std::out_of_range("GomoryHuTree: edge in empty graph");
        }
#endif
    }

    GomoryHuTree(const GomoryHuTree &) = default;
    GomoryHuTree(GomoryHuTree &&other) noexcept
    {
        swap(other);
    }

    GomoryHuTree &operator=(GomoryHuTree other) noexcept
    {
        swap(other);
        return *this;
    }

    int size() const noexcept
    {
        return static_cast<int>(order_.size());
    }

    std::span<const GomoryHuEdge> edges() const noexcept
    {
        return edges_;
    }

    std::optional<GomoryHuCut> min_cut(int u, int v) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        check_vertex(u, size());
        check_vertex(v, size());
#endif
        if (u == v)
        {
            return std::nullopt;
        }
        if (depth_[u] < depth_[v])
        {
            std::swap(u, v);
        }
        int id = -1;
        const auto climb = [&](int &vertex, int level)
        {
            const auto step = up_[level][vertex];
            id = lighter(id, step.edge_id);
            vertex = step.ancestor;
        };
        int distance = depth_[u] - depth_[v];
        for (int d = 0; distance != 0; ++d, distance >>= 1)
        {
            if (distance & 1)
            {
                climb(u, d);
            }
        }
        if (u != v)
        {
            for (int d = static_cast<int>(up_.size()) - 1; d >= 0; --d)
            {
                if (up_[d][u].ancestor != up_[d][v].ancestor)
                {
                    climb(u, d);
                    climb(v, d);
                }
            }
            climb(u, 0);
            climb(v, 0);
        }
        return GomoryHuCut{edges_[id].weight, id};
    }

    std::span<const int> cut_side(int edge_id) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(edge_id) >= edges_.size())
        {
            throw std::out_of_range("GomoryHuTree: edge out of range");
        }
#endif
        const int v = edges_[edge_id].from;
        return std::span<const int>(order_).subspan(first_[v], count_[v]);
    }
};

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
