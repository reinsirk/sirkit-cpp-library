#ifndef SIRKIT_TREE_MO_DEFINED
#define SIRKIT_TREE_MO_DEFINED

class TreeMo
{
public:
    TreeMo(int n, std::span<const std::pair<int, int>> edges, int root = 0)
        : lca_(checked_size(n), edges, root), vertices_(n), edge_ids_(n), chains_(n), times_(n)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (lca_.component_count() > 1)
        {
            throw std::invalid_argument("TreeMo: expected a connected tree");
        }
#endif
        // 行きがけ順で、親が直前の頂点ならその鎖を延ばす。別の枝なら親の位置を保存する。
        for (int v = 0; v < n; ++v)
        {
            const int i = lca_.order_index(v);
            vertices_[i] = v;
            // i 個の先行頂点のうち、まだ帰りがけを通っていないのは v の祖先のみ。
            times_[v] = 2 * i - lca_.depth_of(v) + 1;
        }
        for (int i = 1; i < n; ++i)
        {
            const int parent = lca_.order_index(lca_.parent(vertices_[i]));
            chains_[i] = parent == i - 1 ? chains_[parent] : Chain{i, parent};
        }
        for (std::size_t i = 0; i < edges.size(); ++i)
        {
            const auto [a, b] = edges[i];
            edge_ids_[std::max(lca_.order_index(a), lca_.order_index(b))] = static_cast<int>(i);
        }
        if (n != 0)
        {
            visible_tour_size_ = times_[vertices_.back()];
        }
    }

    TreeMo(const TreeMo &) = default;
    TreeMo(TreeMo &&) noexcept = default;

    TreeMo &operator=(TreeMo other) noexcept
    {
        lca_.swap(other.lca_);
        vertices_.swap(other.vertices_);
        edge_ids_.swap(other.edge_ids_);
        chains_.swap(other.chains_);
        times_.swap(other.times_);
        std::swap(visible_tour_size_, other.visible_tour_size_);
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return lca_.size();
    }

    template <class Add, class Erase, class Answer>
    void run(std::span<const std::pair<int, int>> queries, Add &&add, Erase &&erase,
             Answer &&answer, std::int32_t block_size = 0) const
    {
        run_impl<false>(queries, add, erase, answer, block_size);
    }

    template <class Add, class Erase, class Answer>
    void run_edges(std::span<const std::pair<int, int>> queries, Add &&add, Erase &&erase,
                   Answer &&answer, std::int32_t block_size = 0) const
    {
        run_impl<true>(queries, add, erase, answer, block_size);
    }

private:
    static int checked_size(int n)
    {
        if (n < 0 || n > std::numeric_limits<std::int32_t>::max() / 2)
        {
            throw std::length_error("TreeMo: tour length out of range");
        }
        return n;
    }

    struct Chain
    {
        int first;
        int parent;
    };

    // 鎖の先頭から各端点の祖先までを接頭辞とする。鎖を使わなければ末尾は先頭−1。
    // ends[first] は 2 本の接頭辞の末尾の XOR。片端だけを動かす間、もう一方は変わらない。
    // a と b の大きい方から鎖をたどり、もう一方の接頭辞に含まれる位置で追加と削除を分ける。
    template <class Add, class Erase>
    void move_end(int a, int b, std::vector<int> &ends, Add &add, Erase &erase) const
    {
        while (a != b)
        {
            if (a > b)
            {
                const auto [first, parent] = chains_[a];
                const int low = std::max(first - 1, b);
                const int other = ends[first] ^ a;
                ends[first] = other ^ low;
                const int mid = std::clamp(other, low, a);
                for (int i = a; i > mid; --i)
                {
                    erase(i);
                }
                for (int i = mid; i > low; --i)
                {
                    add(i);
                }
                a = b < first ? parent : b;
            }
            else
            {
                const auto [first, parent] = chains_[b];
                const int low = std::max(first - 1, a);
                const int other = ends[first] ^ low;
                ends[first] = other ^ b;
                const int mid = std::clamp(other, low, b);
                for (int i = low + 1; i <= mid; ++i)
                {
                    erase(i);
                }
                for (int i = mid + 1; i <= b; ++i)
                {
                    add(i);
                }
                b = a < first ? parent : a;
            }
        }
    }

    struct Path
    {
        int left, right, ancestor;
    };
    std::vector<std::size_t> path_order(const Mo &windows, std::span<const Path> paths,
                                        int max_left, std::int32_t block_size) const
    {
        const auto width = windows.block_size(block_size);
        if (max_left >= width || paths.size() < size())
        {
            return windows.order(width);
        }

        // 全てが最初のブロックなら、右端の行きがけ順で安定に数え上げソートできる。
        std::vector<std::size_t> count(size());
        for (const auto &p : paths)
        {
            ++count[p.right];
        }
        for (std::size_t i = 1; i < size(); ++i)
        {
            count[i] += count[i - 1];
        }
        std::vector<std::size_t> order(paths.size());
        for (std::size_t q = paths.size(); q > 0;)
        {
            --q;
            order[--count[paths[q].right]] = q;
        }
        return order;
    }

    template <bool Edges, class Add, class Erase, class Answer>
    void run_impl(std::span<const std::pair<int, int>> queries, Add &add, Erase &erase,
                  Answer &answer, std::int32_t block_size) const
    {
        const auto include = [&](int i)
        {
            if constexpr (Edges)
            {
                std::invoke(add, static_cast<std::size_t>(edge_ids_[i]));
            }
            else
            {
                std::invoke(add, vertices_[i]);
            }
        };
        const auto exclude = [&](int i)
        {
            if constexpr (Edges)
            {
                std::invoke(erase, static_cast<std::size_t>(edge_ids_[i]));
            }
            else
            {
                std::invoke(erase, vertices_[i]);
            }
        };
        Mo windows(visible_tour_size_);
        windows.reserve_queries(queries.size());
        if (static_cast<std::size_t>(visible_tour_size_) == size())
        {
            // 根から全頂点が一直線に並ぶ。パスは区間そのもので、根に近い方の頂点だけ辺版から除く。
            for (auto [u, v] : queries)
            {
                int a = lca_.order_index(u), b = lca_.order_index(v);
                windows.add_query(std::min(a, b) + Edges, std::max(a, b) + 1);
            }
            const auto [left, right] = windows.run(include, exclude, answer, block_size);
            for (int i = left; i < right; ++i)
            {
                exclude(i);
            }
            return;
        }
        std::vector<Path> paths;
        paths.reserve(queries.size());
        int max_left = 0;
        for (auto [u, v] : queries)
        {
            int a = lca_.order_index(u), b = lca_.order_index(v);
            if (a > b)
            {
                std::swap(a, b);
                std::swap(u, v);
            }
            if (a == b)
            {
                // 同じ頂点どうしのパスは全て先頭に集める。両端を動かす必要はない。
                windows.add_query(0, 0);
                paths.push_back({0, 0, u});
            }
            else
            {
                max_left = std::max(max_left, times_[u]);
                windows.add_query(times_[u], times_[v]);
                int ancestor = u;
                if constexpr (!Edges)
                {
                    if (a != 0)
                    {
                        ancestor = lca_.get(u, v);
                    }
                }
                paths.push_back({a, b, ancestor});
            }
        }
        const auto order = path_order(windows, paths, max_left, block_size);
        auto pending = std::span(order);
        while (!pending.empty() && paths[pending.front()].right == 0)
        {
            const std::size_t q = pending.front();
            if constexpr (!Edges)
            {
                std::invoke(add, paths[q].ancestor);
            }
            std::invoke(answer, q);
            if constexpr (!Edges)
            {
                std::invoke(erase, paths[q].ancestor);
            }
            pending = pending.subspan(1);
        }
        if (pending.empty())
        {
            return;
        }
        std::vector<int> ends(size());
        int left = paths[pending.front()].left, right = left;
        // 頂点版はパスの最浅点を別に加える。最浅点が同じなら、
        // 端点の移動はその部分木内で完結し、最浅点と親を結ぶ辺に触れない。
        int correction = paths[pending.front()].ancestor;
        if constexpr (!Edges)
        {
            std::invoke(add, correction);
        }
        for (const auto q : pending)
        {
            const auto [a, b, lca] = paths[q];
            if constexpr (!Edges)
            {
                if (correction != lca)
                {
                    std::invoke(erase, correction);
                }
            }
            move_end(left, a, ends, include, exclude);
            move_end(right, b, ends, include, exclude);
            left = a;
            right = b;
            if constexpr (!Edges)
            {
                if (correction != lca)
                {
                    correction = lca;
                    std::invoke(add, correction);
                }
            }
            std::invoke(answer, q);
        }
        if constexpr (!Edges)
        {
            std::invoke(erase, correction);
        }
        move_end(left, right, ends, include, exclude);
    }

    LCA lca_;
    std::vector<int> vertices_;
    std::vector<int> edge_ids_;
    std::vector<Chain> chains_;
    std::vector<int> times_;
    std::int32_t visible_tour_size_ = 0;
};

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
