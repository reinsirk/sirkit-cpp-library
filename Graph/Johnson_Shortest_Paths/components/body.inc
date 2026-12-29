#ifndef SIRKIT_JOHNSON_SHORTEST_PATHS_DEFINED
#define SIRKIT_JOHNSON_SHORTEST_PATHS_DEFINED

struct JohnsonEdge
{
    int from;
    int to;
    std::int64_t weight;
};

class JohnsonShortestPaths
{
    struct Arc
    {
        int to;
        std::int64_t weight;
    };
    using Row = std::vector<std::optional<std::int64_t>>;

    std::vector<std::size_t> begin_;
    std::vector<Arc> arcs_;
    std::vector<std::int64_t> potential_;
    // 成分分解で使った配列を、成分ごとに探索するときだけ残す。
    std::vector<int> component_, head_, link_;
    bool negative_cycle_ = false;

    enum class Result
    {
        feasible,
        pending,
        cycle
    };

    Result relax(std::span<const JohnsonEdge> edges, int passes, std::vector<int> &hops, int limit)
    {
        for (int pass = 0; pass < passes; ++pass)
        {
            bool improved = false;
            for (const auto &[u, v, w] : edges)
            {
                const auto candidate = potential_[u] + w;
                if (candidate < potential_[v])
                {
                    // 更新に使った歩道が同じ頂点に戻るには、その間の重みの和が負でなければならない。
                    hops[v] = hops[u] + 1;
                    if (hops[v] == limit)
                    {
                        return Result::cycle;
                    }
                    potential_[v] = candidate;
                    improved = true;
                }
            }
            if (!improved)
            {
                return Result::feasible;
            }
        }
        return Result::pending;
    }

    bool build_potentials(std::span<const JohnsonEdge> edges, std::vector<int> &hops)
    {
        const int n = size();
        std::vector<std::pair<int, int>> endpoints;
        endpoints.reserve(edges.size());
        for (const auto &e : edges)
        {
            endpoints.emplace_back(e.from, e.to);
        }
        auto [count, id] = detail::directed_component_ids(n, endpoints);
        std::vector<int> head(count, -1), link(n);
        std::vector<std::size_t> first(static_cast<std::size_t>(count) + 1);
        for (int v = n - 1; v >= 0; --v)
        {
            const int c = id[v];
            link[v] = std::exchange(head[c], v);
            // CSR の累積和を取る前なので、各頂点の出次数をそのまま足せる。
            first[c] += begin_[v + 1];
        }
        std::vector<std::int64_t> incoming(count);
        for (int c = 0; c < count; ++c)
        {
            first[c + 1] += first[c];
        }
        // この後の振り分けで全要素を書き込む。
        auto sorted = std::make_unique_for_overwrite<JohnsonEdge[]>(edges.size());
        for (const auto &e : edges)
        {
            sorted[--first[id[e.from]]] = e;
        }
        bool sweep = count > 1;
        for (int c = 0; c < count; ++c)
        {
            int vertices = 0;
            for (int u = head[c]; u != -1; u = link[u])
            {
                ++vertices;
                potential_[u] = incoming[c];
                hops[u] = 0;
            }
            constexpr int kMaxComponentSize = 32;
            sweep &= vertices <= kMaxComponentSize;
            auto begin = sorted.get() + first[c], end = sorted.get() + first[c + 1];
            auto boundary = std::partition(begin, end, [&](const JohnsonEdge &e)
                                           {
                                               return id[e.to] == c;
                                           });
            if (relax(std::span<const JohnsonEdge>(begin, boundary), vertices, hops, vertices) != Result::feasible)
            {
                return false;
            }
            // 後続成分の全頂点に、流入辺から得た最小の上限を課す。
            bool adjacent = c + 1 == count;
            for (auto it = boundary; it != end; ++it)
            {
                const int next = id[it->to];
                adjacent |= next == c + 1;
                auto &bound = incoming[next];
                bound = std::min(bound, potential_[it->from] + it->weight);
            }
            sweep &= adjacent;
        }
        // 各成分から直後の成分に辺があれば、始点の成分以降はすべて到達できる。
        if (sweep)
        {
            component_ = std::move(id);
            head_ = std::move(head);
            link_ = std::move(link);
        }
        return true;
    }

    struct Search
    {
        struct State
        {
            std::int64_t distance;
            int vertex;
            bool operator<(const State &other) const noexcept
            {
                return distance > other.distance;
            }
        };
        std::vector<State> heap;
        std::vector<std::int64_t> dist;
        Row row;
        std::vector<int> reached;
        static constexpr auto kInf = std::numeric_limits<std::int64_t>::max();

        explicit Search(int n)
            : dist(n, kInf), row(n)
        {
        }

        void run(const JohnsonShortestPaths &g, int source)
        {
            // 全始点を順に処理するとき、前回到達した頂点だけを初期化する。
            for (int v : reached)
            {
                row[v] = std::nullopt;
                dist[v] = kInf;
            }
            reached.clear();
            dist[source] = 0;
            if (!g.component_.empty())
            {
                run_components(g, source);
                return;
            }
            heap.push_back({0, source});
            drain<false>(g, source, 0);
        }

        template <bool ByComponent>
        void drain(const JohnsonShortestPaths &g, int source, int current)
        {
            while (!heap.empty())
            {
                const auto [d, u] = heap.front();
                std::pop_heap(heap.begin(), heap.end());
                heap.pop_back();
                if (d != dist[u])
                {
                    continue;
                }
                reached.push_back(u);
                row[u] = d - g.potential_[source] + g.potential_[u];
                for (auto i = g.begin_[u]; i < g.begin_[u + 1]; ++i)
                {
                    const auto [v, w] = g.arcs_[i];
                    if (d + w < dist[v])
                    {
                        dist[v] = d + w;
                        if constexpr (ByComponent)
                        {
                            const int next = g.component_[v];
                            if (next != current)
                            {
                                continue;
                            }
                        }
                        heap.push_back({d + w, v});
                        std::push_heap(heap.begin(), heap.end());
                    }
                }
            }
        }

        void run_components(const JohnsonShortestPaths &g, int source)
        {
            const int count = static_cast<int>(g.head_.size());
            for (int c = g.component_[source]; c < count; ++c)
            {
                const int first = g.head_[c];
                if (g.link_[first] == -1)
                {
                    const auto d = dist[first];
                    reached.push_back(first);
                    row[first] = d - g.potential_[source] + g.potential_[first];
                    for (auto i = g.begin_[first]; i < g.begin_[first + 1]; ++i)
                    {
                        const auto [v, w] = g.arcs_[i];
                        dist[v] = std::min(dist[v], d + w);
                    }
                    continue;
                }
                // 先行成分からの候補は各頂点につき最小のものだけを使う。
                for (int u = first; u != -1; u = g.link_[u])
                {
                    if (dist[u] != kInf)
                    {
                        heap.push_back({dist[u], u});
                    }
                }
                std::make_heap(heap.begin(), heap.end());
                drain<true>(g, source, c);
            }
        }
    };

    template <typename Consumer>
    friend bool for_each_johnson_distance_row(int, std::span<const JohnsonEdge>, Consumer &&);

public:
    JohnsonShortestPaths(int n, std::span<const JohnsonEdge> edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (n < 0)
        {
            throw std::length_error("JohnsonShortestPaths: negative vertex count");
        }
        const auto cap = (std::numeric_limits<std::int64_t>::max() / 4) / std::max(1, n);
#endif
        begin_.resize(static_cast<std::size_t>(n) + 1);
        potential_.resize(n);
        bool negative = false;
        int previous = 0;
        bool ordered = true;
        for (const auto &[u, v, w] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (u < 0 || u >= n || v < 0 || v >= n)
            {
                throw std::out_of_range("JohnsonShortestPaths: invalid endpoint");
            }
            if (w < -cap || w > cap)
            {
                throw std::out_of_range("JohnsonShortestPaths: weight too large for the vertex count");
            }
#endif
            ++begin_[u + 1];
            ordered = ordered && previous <= u;
            previous = u;
            negative = negative || w < 0;
            if (w < potential_[v])
            {
                potential_[v] = w;
            }
        }
        if (negative)
        {
            // 少数回の緩和で全辺の制約を満たせば、成分分解を省く。
            std::vector<int> hops(n);
            const auto result = relax(edges, 3, hops, n);
            if (result == Result::cycle || (result == Result::pending && !build_potentials(edges, hops)))
            {
                negative_cycle_ = true;
                return;
            }
        }
        for (int u = 0; u < n; ++u)
        {
            begin_[u + 1] += begin_[u];
        }
        if (ordered)
        {
            arcs_.reserve(edges.size());
            for (const auto &[u, v, w] : edges)
            {
                arcs_.push_back({v, w + potential_[u] - potential_[v]});
            }
        }
        else
        {
            arcs_.resize(edges.size());
            for (const auto &[u, v, w] : edges)
            {
                arcs_[begin_[u]++] = {v, w + potential_[u] - potential_[v]};
            }
            // 書き込み後の位置は次の頂点の先頭を指す。
            std::copy_backward(begin_.begin(), begin_.end() - 1, begin_.end());
            begin_[0] = 0;
        }
    }

    JohnsonShortestPaths(const JohnsonShortestPaths &) = default;
    JohnsonShortestPaths(JohnsonShortestPaths &&other) noexcept
        : begin_(std::move(other.begin_)), arcs_(std::move(other.arcs_)),
          potential_(std::move(other.potential_)), component_(std::move(other.component_)), head_(std::move(other.head_)), link_(std::move(other.link_)), negative_cycle_(std::exchange(other.negative_cycle_, false))
    {
    }
    JohnsonShortestPaths &operator=(JohnsonShortestPaths other) noexcept
    {
        begin_.swap(other.begin_);
        arcs_.swap(other.arcs_);
        potential_.swap(other.potential_);
        component_.swap(other.component_);
        head_.swap(other.head_);
        link_.swap(other.link_);
        std::swap(negative_cycle_, other.negative_cycle_);
        return *this;
    }

    int size() const noexcept
    {
        return static_cast<int>(potential_.size());
    }
    bool has_negative_cycle() const noexcept
    {
        return negative_cycle_;
    }
    std::vector<std::optional<std::int64_t>> distances(int source) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (source < 0 || source >= size())
        {
            throw std::out_of_range("JohnsonShortestPaths: invalid source");
        }
#endif
        if (negative_cycle_)
        {
            throw std::domain_error("JohnsonShortestPaths: negative cycle");
        }
        Search search(size());
        search.run(*this, source);
        return std::move(search.row);
    }
};

template <typename Consumer>
bool for_each_johnson_distance_row(int n, std::span<const JohnsonEdge> edges, Consumer &&on_row)
{
    const JohnsonShortestPaths graph(n, edges);
    if (graph.has_negative_cycle())
    {
        return false;
    }
    JohnsonShortestPaths::Search search(n);
    for (int u = 0; u < n; ++u)
    {
        search.run(graph, u);
        std::invoke(on_row, u, std::span<const std::optional<std::int64_t>>(search.row));
    }
    return true;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
