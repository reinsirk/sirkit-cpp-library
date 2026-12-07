#ifndef SIRKIT_DYNAMIC_TREE_DISTANCES_DEFINED
#define SIRKIT_DYNAMIC_TREE_DISTANCES_DEFINED

template <class T = std::int64_t>
struct DynamicTreeDistanceEdge
{
    int from, to;
    T weight;
};

template <std::integral T = std::int64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class DynamicTreeDistances
{
public:
    using Edge = DynamicTreeDistanceEdge<T>;

    DynamicTreeDistances(int n, std::span<const Edge> edges, int root = 0)
    {
        std::vector<std::pair<int, int>> endpoints;
        endpoints.reserve(edges.size());
        for (const auto &[u, v, weight] : edges)
        {
            endpoints.emplace_back(u, v);
        }
        lca_.build(n, endpoints, root);
        std::vector<std::uint64_t> initial(n);
        ranges_.reserve(edges.size());
        weights_.reserve(edges.size());
        for (const auto &[u, v, weight] : edges)
        {
            const int child = lca_.parent(u) == v ? u : v;
            const auto [first, last] = lca_.subtree_range(child);
            initial[first] = static_cast<std::uint64_t>(weight);
            ranges_.emplace_back(first, last);
            weights_.push_back(weight);
        }
        // DFS順では親の時刻が先なので、親の累積値から根距離を作れる。
        std::vector<int> parent_position(n, -1);
        for (int v = 0; v < n; ++v)
        {
            if (const int p = lca_.parent(v); p != -1)
            {
                parent_position[lca_.order_index(v)] = lca_.order_index(p);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            if (const int p = parent_position[i]; p != -1)
            {
                initial[i] += initial[p];
            }
        }
        for (int i = n - 1; i > 0; --i)
        {
            initial[i] -= initial[i - 1];
        }
        differences_ = fenwick_tree<std::uint64_t>(initial);
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return lca_.size();
    }

    [[nodiscard]] std::size_t edge_count() const noexcept
    {
        return weights_.size();
    }

    [[nodiscard]] T weight(std::size_t id) const
    {
        check_edge(id);
        return weights_[id];
    }

    void set_weight(std::size_t id, T weight)
    {
        check_edge(id);
        const auto delta = static_cast<std::uint64_t>(weight) - static_cast<std::uint64_t>(weights_[id]);
        const auto [first, last] = ranges_[id];
        differences_.add(first, delta);
        if (last < differences_.size())
        {
            differences_.add(last, std::uint64_t{0} - delta);
        }
        weights_[id] = weight;
    }

    [[nodiscard]] T root_distance(int vertex)
    {
        return static_cast<T>(root_sum(vertex));
    }

    [[nodiscard]] std::optional<T> distance(int u, int v)
    {
        const int common = lca_.get(u, v);
        if (common == -1)
        {
            return std::nullopt;
        }
        return static_cast<T>(root_sum(u) + root_sum(v) - 2 * root_sum(common));
    }

private:
    [[nodiscard]] std::uint64_t root_sum(int vertex)
    {
        return differences_.sum(0, lca_.order_index(vertex) + 1);
    }

    void check_edge([[maybe_unused]] std::size_t edge) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (edge >= edge_count())
        {
            throw std::out_of_range("dynamic tree distances: edge out of range");
        }
#endif
    }

    LCA lca_;
    fenwick_tree<std::uint64_t> differences_;
    std::vector<T> weights_;
    std::vector<std::pair<int, int>> ranges_;
};

template <std::integral T, class Allocator>
DynamicTreeDistances(int, const std::vector<DynamicTreeDistanceEdge<T>, Allocator> &, int = 0)
    -> DynamicTreeDistances<T>;

template <std::integral T = std::int64_t>
    requires(!std::same_as<T, bool> && sizeof(T) <= sizeof(std::uint64_t))
class DynamicTreeVertexSums
{
    struct Vertex
    {
        int first, last;
        T weight;
    };

    LCA lca_;
    std::vector<Vertex> vertices_;
    fenwick_tree<std::uint64_t> differences_;

    void check_vertex([[maybe_unused]] int vertex) const
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<std::size_t>(vertex) >= size())
        {
            throw std::out_of_range("dynamic tree vertex sums: vertex out of range");
        }
#endif
    }

    [[nodiscard]] std::uint64_t root_sum(int vertex)
    {
        return differences_.sum(0, vertices_[vertex].first + 1);
    }

public:
    DynamicTreeVertexSums(std::span<const T> weights, std::span<const std::pair<int, int>> edges, int root = 0)
    {
        detail::CheckLcaVertexCount(weights.size());
        const int n = static_cast<int>(weights.size());
        lca_.build(n, edges, root);
        vertices_.reserve(n);
        std::vector<std::uint64_t> initial(n);
        for (int vertex = 0; vertex < n; ++vertex)
        {
            const auto [first, last] = lca_.subtree_range(vertex);
            const auto weight = weights[vertex];
            vertices_.push_back({first, last, weight});
            initial[first] += static_cast<std::uint64_t>(weight);
            if (last != n)
            {
                initial[last] -= static_cast<std::uint64_t>(weight);
            }
        }
        differences_ = fenwick_tree<std::uint64_t>(initial);
    }

    DynamicTreeVertexSums(const DynamicTreeVertexSums &) = default;
    DynamicTreeVertexSums(DynamicTreeVertexSums &&) noexcept = default;

    DynamicTreeVertexSums &operator=(DynamicTreeVertexSums other) noexcept
    {
        lca_.swap(other.lca_);
        vertices_.swap(other.vertices_);
        differences_.swap(other.differences_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return lca_.size();
    }

    [[nodiscard]] T weight(int vertex) const
    {
        check_vertex(vertex);
        return vertices_[vertex].weight;
    }

    void add_weight(int vertex, T amount)
    {
        check_vertex(vertex);
        auto &entry = vertices_[vertex];
        const auto delta = static_cast<std::uint64_t>(amount);
        differences_.add(entry.first, delta);
        if (entry.last != differences_.size())
        {
            differences_.add(entry.last, std::uint64_t{0} - delta);
        }
        entry.weight = static_cast<T>(static_cast<std::uint64_t>(entry.weight) + delta);
    }

    [[nodiscard]] std::optional<T> path_sum(int u, int v)
    {
        const int common = lca_.get(u, v);
        if (common == -1)
        {
            return std::nullopt;
        }
        return static_cast<T>(root_sum(u) + root_sum(v) - 2 * root_sum(common) +
                              static_cast<std::uint64_t>(vertices_[common].weight));
    }
};

template <std::integral T, class Allocator>
DynamicTreeVertexSums(const std::vector<T, Allocator> &, std::span<const std::pair<int, int>>, int = 0)
    -> DynamicTreeVertexSums<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
