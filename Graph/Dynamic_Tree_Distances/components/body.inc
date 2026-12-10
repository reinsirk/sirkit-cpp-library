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
    static constexpr unsigned int kBlockBits = 5;
    static constexpr std::uint32_t kBlockWidth = 1U << kBlockBits;
    static constexpr std::uint32_t kBlockMask = kBlockWidth - 1;

    struct Location
    {
        int position = -1, root = -1;
    };
    struct Vertex
    {
        int end;
        T weight;
    };
    struct RmqEntry
    {
        std::uint32_t parent, mask = 0, prefix = 0, suffix = 0;
    };

    std::vector<Location> locations_;
    std::vector<Vertex> vertices_;
    std::vector<RmqEntry> rmq_;
    std::vector<std::uint32_t> minimum_;
    std::uint32_t blocks_ = 0;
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

    void build_rmq()
    {
        const auto size = static_cast<std::uint32_t>(rmq_.size());
        blocks_ = (size + kBlockMask) >> kBlockBits;
        const auto levels = std::bit_width(blocks_);
        minimum_.resize(static_cast<std::size_t>(blocks_) * levels);
        for (std::uint32_t block = 0; block < blocks_; ++block)
        {
            const auto first = block << kBlockBits;
            const auto last = std::min(size, first + kBlockWidth);
            std::uint32_t mask = 0;
            auto prefix = rmq_[first].parent;
            for (auto i = first; i < last; ++i)
            {
                auto &entry = rmq_[i];
                while (mask != 0)
                {
                    const auto top = std::bit_width(mask) - 1;
                    if (rmq_[first + top].parent < entry.parent)
                    {
                        break;
                    }
                    mask ^= 1U << top;
                }
                mask |= 1U << (i - first);
                prefix = std::min(prefix, entry.parent);
                entry.mask = mask;
                entry.prefix = prefix;
            }
            minimum_[block] = prefix;
            auto suffix = rmq_[last - 1].parent;
            for (auto i = last; i != first;)
            {
                auto &entry = rmq_[--i];
                suffix = std::min(suffix, entry.parent);
                entry.suffix = suffix;
            }
        }
        for (unsigned int level = 1; level < levels; ++level)
        {
            const auto *previous = minimum_.data() + static_cast<std::size_t>(level - 1) * blocks_;
            auto *row = minimum_.data() + static_cast<std::size_t>(level) * blocks_;
            const auto half = 1U << (level - 1);
            for (std::uint32_t block = 0; block + 2 * half <= blocks_; ++block)
            {
                row[block] = std::min(previous[block], previous[block + half]);
            }
        }
    }

    // a<b。DFS順で(a,b]の頂点の親のうち、最小のDFS添字が共通祖先。
    [[nodiscard]] int common_ancestor(int a, int b, int root) const noexcept
    {
        if (b < vertices_[a].end)
        {
            return a;
        }
        // 根以外に分岐がなければ、祖先でない二頂点は根から別方向へ進む。
        if (rmq_.empty())
        {
            return root;
        }
        const auto first = static_cast<std::uint32_t>(a) + 1;
        const auto last = static_cast<std::uint32_t>(b);
        const auto left = first >> kBlockBits, right = last >> kBlockBits;
        if (left == right)
        {
            const auto mask = rmq_[last].mask & (~std::uint32_t{0} << (first & kBlockMask));
            return static_cast<int>(rmq_[(left << kBlockBits) + std::countr_zero(mask)].parent);
        }
        auto minimum = std::min(rmq_[first].suffix, rmq_[last].prefix);
        if (left + 1 < right)
        {
            const auto level = std::bit_width(right - left - 1) - 1;
            const auto *row = minimum_.data() + static_cast<std::size_t>(level) * blocks_;
            minimum = std::min({minimum, row[left + 1], row[right - (1U << level)]});
        }
        return static_cast<int>(minimum);
    }

    void swap(DynamicTreeVertexSums &other) noexcept
    {
        locations_.swap(other.locations_);
        vertices_.swap(other.vertices_);
        rmq_.swap(other.rmq_);
        minimum_.swap(other.minimum_);
        std::swap(blocks_, other.blocks_);
        differences_.swap(other.differences_);
    }

public:
    DynamicTreeVertexSums(std::span<const T> weights, std::span<const std::pair<int, int>> edges, int root = 0)
    {
        detail::CheckLcaVertexCount(weights.size());
        const int n = static_cast<int>(weights.size());
#ifndef SKIP_RUNTIME_CHECKS
        if ((n == 0 && root != 0) || (n != 0 && (root < 0 || root >= n)))
        {
            throw std::out_of_range("dynamic tree vertex sums: root out of range");
        }
#endif
        const detail::LcaCsrGraph graph(n, edges);
        locations_.resize(weights.size());
        vertices_.reserve(weights.size());
        rmq_.reserve(weights.size());
        std::vector<std::pair<int, int>> pending;
        pending.reserve(weights.size());
        bool has_internal_fork = false;
        for (int candidate = -1; candidate < n && vertices_.size() < weights.size(); ++candidate)
        {
            const int start = candidate == -1 ? root : candidate;
            if (locations_[start].root != -1)
            {
                continue;
            }
            const auto component = static_cast<int>(vertices_.size());
            locations_[start].root = component;
            pending.emplace_back(start, -1);
            while (!pending.empty())
            {
                const auto [vertex, parent] = pending.back();
                pending.pop_back();
                const auto position = static_cast<int>(vertices_.size());
                locations_[vertex].position = position;
                vertices_.push_back({1, weights[vertex]});
                rmq_.push_back({static_cast<std::uint32_t>(parent == -1 ? position : locations_[parent].position)});
                const auto adjacent = graph[vertex];
                has_internal_fork |= (parent != -1) & (adjacent.size() >= 3);
                for (const int neighbor : adjacent)
                {
                    if (neighbor == parent)
                    {
                        continue;
                    }
                    if (locations_[neighbor].root != -1)
                    {
#ifndef SKIP_RUNTIME_CHECKS
                        throw std::invalid_argument("dynamic tree vertex sums: cycle or parallel edges");
#else
                        continue;
#endif
                    }
                    locations_[neighbor].root = component;
                    pending.emplace_back(neighbor, vertex);
                }
            }
        }

        std::vector<std::uint64_t> initial(weights.size() + 1);
        for (int i = n; i != 0;)
        {
            --i;
            auto &vertex = vertices_[i];
            const auto parent = static_cast<int>(rmq_[i].parent);
            if (parent != i)
            {
                vertices_[parent].end += vertex.end;
            }
            vertex.end += i;
            const auto weight = static_cast<std::uint64_t>(vertex.weight);
            initial[i] += weight;
            initial[vertex.end] -= weight;
        }
        initial.pop_back();
        differences_ = fenwick_tree<std::uint64_t>(initial);

        if (has_internal_fork)
        {
            build_rmq();
        }
        else
        {
            std::vector<RmqEntry>().swap(rmq_);
        }
    }

    DynamicTreeVertexSums(const DynamicTreeVertexSums &) = default;
    DynamicTreeVertexSums(DynamicTreeVertexSums &&other) noexcept { swap(other); }

    DynamicTreeVertexSums &operator=(DynamicTreeVertexSums other) noexcept
    {
        swap(other);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return locations_.size();
    }

    [[nodiscard]] T weight(int vertex) const
    {
        check_vertex(vertex);
        return vertices_[locations_[vertex].position].weight;
    }

    void add_weight(int vertex, T amount)
    {
        check_vertex(vertex);
        const auto position = locations_[vertex].position;
        auto &entry = vertices_[position];
        const auto delta = static_cast<std::uint64_t>(amount);
        differences_.add(position, delta);
        if (entry.end != differences_.size())
        {
            differences_.add(entry.end, std::uint64_t{0} - delta);
        }
        entry.weight = static_cast<T>(static_cast<std::uint64_t>(entry.weight) + delta);
    }

    [[nodiscard]] std::optional<T> path_sum(int u, int v)
    {
        check_vertex(u);
        check_vertex(v);
        auto a = locations_[u];
        auto b = locations_[v];
        if (a.root != b.root)
        {
            return std::nullopt;
        }
        if (a.position == b.position)
        {
            return vertices_[a.position].weight;
        }
        if (a.position > b.position)
        {
            std::swap(a.position, b.position);
        }
        const auto common = common_ancestor(a.position, b.position, a.root);
        const auto weight = static_cast<std::uint64_t>(vertices_[common].weight);
        if (common == a.position)
        {
            return static_cast<T>(differences_.sum(a.position + 1, b.position + 1) + weight);
        }
        return static_cast<T>(differences_.sum(0, a.position + 1) +
                              differences_.sum(0, b.position + 1) -
                              2 * differences_.sum(0, common + 1) + weight);
    }
};

template <std::integral T, class Allocator>
DynamicTreeVertexSums(const std::vector<T, Allocator> &, std::span<const std::pair<int, int>>, int = 0)
    -> DynamicTreeVertexSums<T>;

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
