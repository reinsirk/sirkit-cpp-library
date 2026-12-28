#ifndef SIRKIT_DIRECTED_POSTMAN_ROUTE_DEFINED
#define SIRKIT_DIRECTED_POSTMAN_ROUTE_DEFINED

struct DirectedPostmanEdge
{
    int from, to;
    std::int64_t weight;
};

struct DirectedPostmanPlan
{
    std::int64_t cost;
    int finish;
    std::vector<int> traversals;
};

struct DirectedPostmanRoute
{
    std::int64_t cost;
    std::vector<int> vertices, edge_ids;
};

namespace detail
{
inline void check_directed_postman_size(int n, std::size_t m)
{
    constexpr int limit = std::numeric_limits<int>::max() - 2;
    if (n < 1)
    {
        throw std::invalid_argument("directed postman: no starting vertex");
    }
    if (n > limit || m > static_cast<std::size_t>(limit))
    {
        throw std::length_error("directed postman: graph too large");
    }
}

inline std::int64_t add_directed_postman_cost(std::int64_t cost, std::int64_t extra)
{
    if (extra > std::numeric_limits<std::int64_t>::max() - cost)
    {
        throw std::overflow_error("directed postman: cost overflow");
    }
    return cost + extra;
}

struct DirectedPostmanGraph
{
    std::vector<int> head, next;

    // 供給点か需要点が一つなら、全ての追加分が同じ頂点から出るか、そこへ向かう。
    // 需要点が一つのときは逆向きに探索し、元の辺 ID はそのまま使う。
    bool route_via_hub(std::span<const DirectedPostmanEdge> edges, int hub, bool reverse,
                     std::vector<int> &balance, int &finish, std::vector<int> &counts, std::int64_t &cost) const
    {
        std::vector<int> incoming, prev;
        if (reverse)
        {
            incoming.assign(head.size(), -1);
            prev.resize(edges.size());
            for (int i = 0; i < static_cast<int>(edges.size()); ++i)
            {
                prev[i] = std::exchange(incoming[edges[i].to], i);
            }
        }
        const auto &first = reverse ? incoming : head;
        const auto &link = reverse ? prev : next;
        using Distance = std::uint64_t;
        using Entry = std::pair<Distance, int>;
        // 最短距離は全辺の重みの合計以下。そこに1辺を足しても符号なし64ビットに収まる。
        std::vector<Distance> distance(head.size(), std::numeric_limits<Distance>::max());
        std::vector<int> parent(head.size()), order;
        std::vector<Entry> heap{{0, hub}};
        distance[hub] = 0;
        while (!heap.empty())
        {
            std::pop_heap(heap.begin(), heap.end(), std::greater<Entry>{});
            const auto [d, u] = heap.back();
            heap.pop_back();
            if (d != distance[u])
            {
                continue;
            }
            order.push_back(u);
            for (int i = first[u]; i != -1; i = link[i])
            {
                const auto &e = edges[i];
                const int v = reverse ? e.from : e.to;
                const Distance candidate = d + static_cast<Distance>(e.weight);
                if (candidate < distance[v])
                {
                    distance[v] = candidate;
                    parent[v] = i;
                    heap.emplace_back(candidate, v);
                    std::push_heap(heap.begin(), heap.end(), std::greater<Entry>{});
                }
            }
        }
        if (finish == -1)
        {
            // 一番遠い供給点の1単位を余らせる。到達不能の供給点があればそちらを優先する。
            for (int v = 0; v < static_cast<int>(head.size()); ++v)
            {
                if (balance[v] > 0 && (finish == -1 || distance[v] > distance[finish]))
                {
                    finish = v;
                }
            }
            --balance[finish];
        }
        // 距離が等しい辺でも親は子より先に確定する。逆順にたどれば部分木の量を一度で集計できる。
        while (order.size() > 1)
        {
            const int v = order.back();
            order.pop_back();
            const int i = parent[v];
            const int amount = reverse ? balance[v] : -balance[v];
            const auto &e = edges[i];
            balance[reverse ? e.to : e.from] += balance[v];
            counts[i] += amount;
            if (amount > 0)
            {
                if (e.weight > (std::numeric_limits<std::int64_t>::max() - cost) / amount)
                {
                    throw std::overflow_error("directed postman: cost overflow");
                }
                cost += e.weight * amount;
            }
        }
        return balance[hub] == 0;
    }

    [[nodiscard]] std::optional<DirectedPostmanPlan> solve(int n, std::span<const DirectedPostmanEdge> edges,
                                                           int start, int finish, bool restore)
    {
        check_directed_postman_size(n, edges.size());
#ifndef SKIP_RUNTIME_CHECKS
        const auto check = [n](int v)
        {
            if (v < 0 || v >= n)
            {
                throw std::out_of_range("directed postman: vertex out of range");
            }
        };
        check(start);
        if (finish != -1)
        {
            check(finish);
        }
#endif
        head.assign(n, -1);
        next.resize(edges.size());
        std::vector<int> balance(n);
        std::int64_t cost = 0;
        for (int i = 0; i < static_cast<int>(edges.size()); ++i)
        {
            const auto [u, v, weight] = edges[i];
#ifndef SKIP_RUNTIME_CHECKS
            check(u);
            check(v);
            if (weight < 0)
            {
                throw std::invalid_argument("directed postman: negative weight");
            }
#endif
            cost = add_directed_postman_cost(cost, weight);
            next[i] = std::exchange(head[u], i);
            --balance[u];
            ++balance[v];
        }

        ++balance[start];
        if (finish != -1)
        {
            --balance[finish];
        }
        int supply_vertex = -1, demand_vertex = -1, demand = 0;
        for (int v = 0; v < n; ++v)
        {
            if (balance[v] > 0)
            {
                supply_vertex = supply_vertex == -1 ? v : -2;
            }
            if (balance[v] < 0)
            {
                demand_vertex = demand_vertex == -1 ? v : -2;
                demand -= balance[v];
            }
        }

        // 元の各辺を1回ずつ通れば次数が合う。復元時は歩道の長さで連結性も判定できる。
        if (restore && demand == 0)
        {
            return DirectedPostmanPlan{cost, finish == -1 ? supply_vertex : finish, {}};
        }

        // 入出次数が一致する別成分は、流量だけを調べても検出できない。
        std::vector<unsigned char> reached(n);
        std::vector<int> work;
        work.reserve(std::min(static_cast<std::size_t>(n), edges.size() + 1));
        std::size_t seen = 0;
        work.push_back(start);
        reached[start] = 1;
        for (std::size_t j = 0; j != work.size(); ++j)
        {
            const int u = work[j];
            for (int i = head[u]; i != -1; i = next[i])
            {
                ++seen;
                const int v = edges[i].to;
                if (!reached[v])
                {
                    reached[v] = 1;
                    work.push_back(v);
                }
            }
        }
        if (seen != edges.size() || (finish != -1 && !reached[finish]))
        {
            return std::nullopt;
        }

        // 追加する辺の「出る本数 - 入る本数」を balance に合わせる。
        // 終点自由なら供給が1だけ余る。余った頂点を実際の終点にする。
        std::vector<int> counts(edges.size(), 1);
        if (demand != 0 && (supply_vertex >= 0 || demand_vertex >= 0))
        {
            const bool reverse = supply_vertex < 0;
            const int hub = reverse ? demand_vertex : supply_vertex;
            if (!route_via_hub(edges, hub, reverse, balance, finish, counts, cost))
            {
                return std::nullopt;
            }
        }
        else if (demand != 0)
        {
            MinCostFlow<int> flow(n + 2);
            const int source = n, sink = n + 1;
            flow.reserve_edges(edges.size() + static_cast<std::size_t>(n));
            for (int v = 0; v < n; ++v)
            {
                if (balance[v] > 0)
                {
                    flow.add_edge(source, v, balance[v], 0);
                }
                if (balance[v] < 0)
                {
                    flow.add_edge(v, sink, -balance[v], 0);
                }
            }
            std::size_t id = flow.edge_count();
            for (const auto &[u, v, weight] : edges)
            {
                if (u != v)
                {
                    flow.add_edge(u, v, demand, weight);
                }
            }
            const auto [sent, extra] = flow.flow(source, sink, demand);
            if (sent != demand)
            {
                return std::nullopt;
            }
            cost = add_directed_postman_cost(cost, extra);
            for (std::size_t i = 0; i < edges.size(); ++i)
            {
                const auto &e = edges[i];
                if (e.from != e.to)
                {
                    const int copies = flow.get_edge(id++).flow;
                    counts[i] += copies;
                    balance[e.from] -= copies;
                    balance[e.to] += copies;
                }
            }
        }
        if (finish == -1)
        {
            finish = static_cast<int>(std::find(balance.begin(), balance.end(), 1) - balance.begin());
        }
        return DirectedPostmanPlan{cost, finish, std::move(counts)};
    }
};

inline std::size_t directed_postman_length(std::span<const int> counts, std::size_t limit)
{
    std::size_t length = 0;
    for (int count : counts)
    {
        if (static_cast<std::size_t>(count) > limit - length)
        {
            throw std::length_error("directed postman: route too long");
        }
        length += static_cast<std::size_t>(count);
    }
    return length;
}
} // namespace detail

[[nodiscard]] inline std::optional<DirectedPostmanPlan>
minimum_directed_postman_plan(int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1)
{
    return detail::DirectedPostmanGraph{}.solve(n, edges, start, finish, false);
}

[[nodiscard]] inline std::optional<DirectedPostmanRoute>
minimum_directed_postman_route(int n, std::span<const DirectedPostmanEdge> edges, int start = 0, int finish = -1)
{
    detail::DirectedPostmanGraph graph;
    auto plan = graph.solve(n, edges, start, finish, true);
    if (!plan)
    {
        return std::nullopt;
    }
    DirectedPostmanRoute result{plan->cost, {}, {}};
    const bool once = plan->traversals.empty(); // 復元時は空の回数列で全辺1回を表す。
    const auto length = once ? edges.size()
                             : detail::directed_postman_length(plan->traversals, result.vertices.max_size() - 1);
    result.vertices.resize(length + 1);
    result.edge_ids.resize(length);
    std::size_t top = 0, end = length; // Hierholzer法。左端は探索スタック、右端は確定した歩道。
    result.vertices[0] = start;
    for (;;)
    {
        int &id = graph.head[result.vertices[top]];
        if (id != -1)
        {
            result.edge_ids[top] = id;
            result.vertices[++top] = edges[id].to;
            if (once || --plan->traversals[id] == 0)
            {
                id = graph.next[id];
            }
        }
        else
        {
            if (top == 0)
            {
                if (end != 0)
                {
                    return std::nullopt;
                }
                return result;
            }
            result.vertices[end] = result.vertices[top];
            result.edge_ids[--end] = result.edge_ids[--top];
        }
    }
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
