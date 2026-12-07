#ifndef SIRKIT_INCREMENTAL_MINIMUM_SPANNING_FOREST_DEFINED
#define SIRKIT_INCREMENTAL_MINIMUM_SPANNING_FOREST_DEFINED

struct IncrementalMsfInsertion
{
    std::size_t edge_id;
    bool selected;
    std::optional<std::size_t> removed_edge;
};

namespace detail
{
class IncrementalMsfWeight
{
    std::uint64_t low_ = 0;
    std::int64_t high_ = 0;

public:
    void add(std::int64_t weight) noexcept
    {
        const auto low = low_ + static_cast<std::uint64_t>(weight);
        high_ += static_cast<int>(low < low_) - static_cast<int>(weight < 0);
        low_ = low;
    }

    void remove(std::int64_t weight) noexcept
    {
        const auto bits = static_cast<std::uint64_t>(weight);
        high_ += static_cast<int>(weight < 0) - static_cast<int>(low_ < bits);
        low_ -= bits;
    }

    std::int64_t value() const
    {
        const auto weight = static_cast<std::int64_t>(low_);
        if (high_ != -static_cast<int>(weight < 0))
        {
            throw std::overflow_error("IncrementalMinimumSpanningForest: total weight does not fit int64_t");
        }
        return weight;
    }
};

inline std::size_t incremental_msf_node_count(int n)
{
    constexpr auto kMaxNodes = static_cast<std::size_t>(std::numeric_limits<int>::max());
    if (n < 0 || static_cast<std::size_t>(n) > (kMaxNodes + 1) / 2)
    {
        throw std::length_error("IncrementalMinimumSpanningForest: vertex count exceeds capacity");
    }
    return n == 0 ? 0 : static_cast<std::size_t>(n) * 2 - 1;
}

inline std::size_t take_incremental_msf_edge_id(std::size_t &edge_count)
{
    if (edge_count == std::numeric_limits<std::size_t>::max())
    {
        throw std::overflow_error("IncrementalMinimumSpanningForest: edge ID exhausted");
    }
    return edge_count++;
}
} // namespace detail

class IncrementalMinimumSpanningForest
{
    using Weight = std::int64_t;
    static constexpr auto kMaximumWeight = std::numeric_limits<Weight>::max();
    static constexpr int kRootSlot = std::numeric_limits<int>::max();

    struct Node
    {
        Weight weight = kMaximumWeight;
        int parent = -1;
        int slot = kRootSlot;
        unsigned subtree_size = 1;
    };

    std::vector<Node> nodes_;
    std::vector<std::size_t> edge_ids_;
    detail::IncrementalMsfWeight total_;
    std::size_t edges_ = 0;
    int components_ = 0;
    Weight maximum_weight_ = std::numeric_limits<Weight>::min();
    int until_weight_refresh_ = 0;
    int recent_endpoint_ = -1;

    static bool heavier(const Node &a, const Node &b) noexcept
    {
        // Slots break ties between edges already in the forest. The reserved
        // root slot orders above even a real edge of weight INT64_MAX.
        return a.weight != b.weight ? a.weight > b.weight : a.slot > b.slot;
    }

    void promote(int vertex) noexcept
    {
        auto &child = nodes_[vertex];
        auto &parent = nodes_[child.parent];
        child.parent = parent.parent;
        parent.subtree_size -= child.subtree_size;
        // Rotate past a heavier label, or keep the heavier child label
        // while skipping its parent. Both preserve path bottlenecks.
        if (!heavier(child, parent))
        {
            child.subtree_size += parent.subtree_size;
            parent.parent = vertex;
            std::swap(child.weight, parent.weight);
            std::swap(child.slot, parent.slot);
        }
    }

    void rebalance_path(int vertex) noexcept
    {
        while (nodes_[vertex].parent >= 0)
        {
            const int parent = nodes_[vertex].parent;
            if (3 * nodes_[vertex].subtree_size > 2 * nodes_[parent].subtree_size)
            {
                promote(vertex);
            }
            else
            {
                vertex = parent;
            }
        }
    }

    void access_root(int vertex) noexcept
    {
        for (int parent = nodes_[vertex].parent; parent >= 0; parent = nodes_[vertex].parent)
        {
            // With a heavier child label, the parent is not a root.
            // Let the parent move first when the child can still skip it.
            if (heavier(nodes_[vertex], nodes_[parent]) &&
                !heavier(nodes_[nodes_[parent].parent], nodes_[vertex]))
            {
                promote(parent);
            }
            promote(vertex);
        }
    }

    IncrementalMsfInsertion insert_with_access(int from, int to, Weight weight, std::size_t id) noexcept
    {
        access_root(from);
        access_root(to);
        auto &edge = nodes_[from];
        if (edge.parent < 0)
        {
            edge.parent = to;
            edge.weight = weight;
            edge.slot = size() - components_;
            nodes_[to].subtree_size += edge.subtree_size;
            edge_ids_[edge.slot] = id;
            --components_;
            total_.add(weight);
            return {id, true, std::nullopt};
        }
        if (weight >= edge.weight)
        {
            return {id, false, std::nullopt};
        }
        const auto removed = std::exchange(edge_ids_[edge.slot], id);
        total_.remove(edge.weight);
        total_.add(weight);
        edge.weight = weight;
        return {id, true, removed};
    }

    int maximum_on_path(int first, int second) const noexcept
    {
        int best = -1;
        while (first != second)
        {
            // A proper ancestor has a strictly larger subtree, so the walk
            // from the smaller side cannot step past the common ancestor.
            if (nodes_[first].subtree_size > nodes_[second].subtree_size)
            {
                std::swap(first, second);
            }
            const auto &edge = nodes_[first];
            if (edge.parent < 0)
            {
                return -1;
            }
            if (best < 0 || heavier(edge, nodes_[best]))
            {
                best = first;
            }
            first = edge.parent;
        }
        return best;
    }

    void adjust_ancestors(int vertex, int delta) noexcept
    {
        while (vertex >= 0)
        {
            nodes_[vertex].subtree_size += delta;
            vertex = nodes_[vertex].parent;
        }
    }

    void stitch_disjoint(int first, int second, Node incoming) noexcept
    {
        // The current nodes have exact sizes. Only their ancestors may still
        // need the pending size changes from moves already performed.
        int first_delta = 0;
        int second_delta = 0;
        for (;;)
        {
            while (heavier(incoming, nodes_[first]))
            {
                first = nodes_[first].parent;
                nodes_[first].subtree_size += first_delta;
            }
            while (heavier(incoming, nodes_[second]))
            {
                second = nodes_[second].parent;
                nodes_[second].subtree_size += second_delta;
            }

            if (nodes_[first].subtree_size > nodes_[second].subtree_size)
            {
                std::swap(first, second);
                std::swap(first_delta, second_delta);
            }
            auto &child = nodes_[first];
            auto &parent = nodes_[second];
            const auto previous = child;
            const auto moved = static_cast<int>(child.subtree_size);
            child.weight = incoming.weight;
            child.slot = incoming.slot;
            child.parent = second;
            parent.subtree_size += moved;
            second_delta += moved;
            if (previous.parent < 0)
            {
                adjust_ancestors(parent.parent, second_delta);
                break;
            }
            first_delta -= moved;
            first = previous.parent;
            incoming = previous;
            nodes_[first].subtree_size += first_delta;
        }
    }

    bool try_get_peak(int first, int second, Weight weight, int &peak, bool &reject) const noexcept
    {
        // A rejection only needs the path between the endpoints. A replacement
        // can also touch the ancestors above it, so certify those within the
        // same budget before skipping rebalancing.
        peak = -1;
        reject = false;
        int remaining = 16;
        for (; first != second; --remaining)
        {
            if (remaining == 0)
            {
                return false;
            }
            if (nodes_[first].subtree_size > nodes_[second].subtree_size)
            {
                std::swap(first, second);
            }
            const auto &edge = nodes_[first];
            if (edge.parent < 0)
            {
                first = second;
                peak = -1;
                break;
            }
            if (peak < 0 || heavier(edge, nodes_[peak]))
            {
                peak = first;
            }
            first = edge.parent;
        }
        if (peak >= 0 && weight >= nodes_[peak].weight)
        {
            reject = true;
            return true;
        }
        for (; first >= 0 && remaining > 0; --remaining)
        {
            first = nodes_[first].parent;
        }
        return first < 0;
    }

public:
    explicit IncrementalMinimumSpanningForest(int n)
        : nodes_((detail::incremental_msf_node_count(n) + 1) / 2),
          edge_ids_(nodes_.size() - static_cast<std::size_t>(n != 0)), components_(n)
    {
    }

    IncrementalMinimumSpanningForest(const IncrementalMinimumSpanningForest &) = default;
    IncrementalMinimumSpanningForest(IncrementalMinimumSpanningForest &&other) noexcept
        : nodes_(std::move(other.nodes_)), edge_ids_(std::move(other.edge_ids_)), total_(std::exchange(other.total_, {})),
          edges_(std::exchange(other.edges_, 0)), components_(std::exchange(other.components_, 0)),
          maximum_weight_(std::exchange(other.maximum_weight_, std::numeric_limits<Weight>::min())),
          until_weight_refresh_(std::exchange(other.until_weight_refresh_, 0)),
          recent_endpoint_(std::exchange(other.recent_endpoint_, -1))
    {
        other.nodes_.clear();
        other.edge_ids_.clear();
    }

    IncrementalMinimumSpanningForest &operator=(IncrementalMinimumSpanningForest other) noexcept
    {
        nodes_.swap(other.nodes_);
        edge_ids_.swap(other.edge_ids_);
        std::swap(total_, other.total_);
        std::swap(edges_, other.edges_);
        std::swap(components_, other.components_);
        std::swap(maximum_weight_, other.maximum_weight_);
        std::swap(until_weight_refresh_, other.until_weight_refresh_);
        std::swap(recent_endpoint_, other.recent_endpoint_);
        return *this;
    }

    int size() const noexcept
    {
        return static_cast<int>(nodes_.size());
    }

    std::size_t edge_count() const noexcept
    {
        return edges_;
    }

    int component_count() const noexcept
    {
        return components_;
    }

    std::int64_t total_weight() const
    {
        return total_.value();
    }

    IncrementalMsfInsertion add_edge(int from, int to, std::int64_t weight)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (from < 0 || from >= size() || to < 0 || to >= size())
        {
            throw std::out_of_range("IncrementalMinimumSpanningForest: edge endpoint out of range");
        }
#endif
        const auto id = detail::take_incremental_msf_edge_id(edges_);
        if (from == to)
        {
            return {id, false, std::nullopt};
        }
        const bool adjacent_in_stream = std::exchange(recent_endpoint_, to) == from;
        if (components_ == 1)
        {
            // After connectivity, replacements can only lower the largest
            // selected weight. One scan per n calls keeps a usable upper bound.
            if (until_weight_refresh_ == 0)
            {
                maximum_weight_ = std::numeric_limits<Weight>::min();
                for (const auto &link : nodes_)
                {
                    if (link.parent >= 0)
                    {
                        maximum_weight_ = std::max(maximum_weight_, link.weight);
                    }
                }
                until_weight_refresh_ = size();
            }
            --until_weight_refresh_;
            if (weight >= maximum_weight_)
            {
                return {id, false, std::nullopt};
            }
        }
        if (adjacent_in_stream)
        {
            // The next insertion often starts at the endpoint just made root.
            return insert_with_access(from, to, weight, id);
        }

        int maximum;
        bool reject;
        if (!try_get_peak(from, to, weight, maximum, reject))
        {
            rebalance_path(from);
            rebalance_path(to);
            maximum = maximum_on_path(from, to);
        }
        if (reject)
        {
            return {id, false, std::nullopt};
        }
        if (maximum < 0)
        {
            const auto slot = size() - components_;
            stitch_disjoint(from, to, {weight, -1, slot});
            edge_ids_[slot] = id;
            --components_;
            total_.add(weight);
            return {id, true, std::nullopt};
        }
        auto &edge = nodes_[maximum];
        if (weight >= edge.weight)
        {
            return {id, false, std::nullopt};
        }
        const int slot = edge.slot;
        const auto removed = std::exchange(edge_ids_[slot], id);
        total_.remove(edge.weight);
        total_.add(weight);
        adjust_ancestors(edge.parent, -static_cast<int>(edge.subtree_size));
        edge = {kMaximumWeight, -1, kRootSlot, edge.subtree_size};
        stitch_disjoint(from, to, {weight, -1, slot});
        return {id, true, removed};
    }
};

#endif
