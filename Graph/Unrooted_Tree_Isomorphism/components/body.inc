#ifndef SIRKIT_UNROOTED_TREE_ISOMORPHISM_DEFINED
#define SIRKIT_UNROOTED_TREE_ISOMORPHISM_DEFINED

namespace detail
{
using TreeShapeEdge = std::pair<int, int>;

inline void check_tree_shape_size(int n)
{
    if (n < 0 || n > std::numeric_limits<int>::max() / 4)
    {
        throw std::length_error("unrooted tree isomorphism: vertex count");
    }
}

class TreeShapeRoots
{
public:
    TreeShapeRoots(int n, std::span<const TreeShapeEdge> edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        const int count = std::max(0, n - 1);
        if (edges.size() != static_cast<std::size_t>(count))
        {
            throw std::invalid_argument("unrooted tree isomorphism: number of edges");
        }
#endif
        if (n == 0)
        {
            return;
        }
        // 0 を残して葉を順に除く。隣接頂点番号の XOR は次数1で唯一の隣接頂点になる。
        std::vector<int> degree(n), subtree(n, 1), largest_child(n);
        parent_.resize(n);
        for (const auto &[u, v] : edges)
        {
#ifndef SKIP_RUNTIME_CHECKS
            if (static_cast<unsigned>(u) >= static_cast<unsigned>(n) || static_cast<unsigned>(v) >= static_cast<unsigned>(n))
            {
                throw std::out_of_range("unrooted tree isomorphism: edge endpoint");
            }
#endif
            ++degree[u];
            ++degree[v];
            parent_[u] ^= v;
            parent_[v] ^= u;
        }
        for (int start = 1; start < n; ++start)
        {
            int v = start;
            while (v != 0 && degree[v] == 1)
            {
                const int p = parent_[v];
                degree[v] = 0;
                --degree[p];
                parent_[p] ^= v;
                subtree[p] += subtree[v];
                largest_child[p] = std::max(largest_child[p], subtree[v]);
                v = p;
            }
        }
#ifndef SKIP_RUNTIME_CHECKS
        if (subtree[0] != n)
        {
            throw std::invalid_argument("unrooted tree isomorphism: cycle or disconnected");
        }
#endif
        parent_[0] = -1;
        for (int v = 0; v < n; ++v)
        {
            if (std::max(largest_child[v], n - subtree[v]) <= n / 2)
            {
                centers_.push_back(v);
            }
        }
    }

    [[nodiscard]] std::vector<int> append_parents(std::vector<int> &combined) const
    {
        std::vector<int> roots;
        combined.reserve(combined.size() + centers_.size() * parent_.size());
        for (int center : centers_)
        {
            const int base = static_cast<int>(combined.size());
            for (int p : parent_)
            {
                combined.push_back(base + p);
            }
            // 根を0から重心に移すとき、両者を結ぶ経路上の親だけが変わる。
            int previous = -1;
            for (int v = center; v != -1; v = parent_[v])
            {
                combined[base + v] = previous;
                previous = base + v;
            }
            roots.push_back(base + center);
        }
        return roots;
    }

private:
    std::vector<int> parent_, centers_;
};

struct TreeChildDifference
{
    int extra_class = -1;
    int missing = -1;
};

inline std::optional<TreeChildDifference> tree_child_difference(
    std::span<const int> left, std::span<const int> right, std::span<const int> classes)
{
    if (left.size() < right.size() || left.size() - right.size() > 1)
    {
        return std::nullopt;
    }
    TreeChildDifference difference;
    std::size_t i = 0, j = 0;
    while (i < left.size() || j < right.size())
    {
        if (i < left.size() && j < right.size() && classes[left[i]] == classes[right[j]])
        {
            ++i;
            ++j;
        }
        else if (j == right.size() || (i < left.size() && classes[left[i]] < classes[right[j]]))
        {
            if (difference.extra_class != -1)
            {
                return std::nullopt;
            }
            difference.extra_class = classes[left[i++]];
        }
        else
        {
            if (difference.missing != -1)
            {
                return std::nullopt;
            }
            difference.missing = right[j++];
        }
    }
    return difference;
}
}

inline bool unrooted_trees_equal(int n, std::span<const std::pair<int, int>> first, std::span<const std::pair<int, int>> second)
{
    detail::check_tree_shape_size(n);
    std::vector<int> parents;
    const auto a = detail::TreeShapeRoots(n, first).append_parents(parents);
    const auto b = detail::TreeShapeRoots(n, second).append_parents(parents);
    if (n == 0)
    {
        return true;
    }
    const auto classes = rooted_subtree_classes(parents).class_id;
    for (int x : a)
    {
        for (int y : b)
        {
            if (classes[x] == classes[y])
            {
                return true;
            }
        }
    }
    return false;
}

inline std::vector<int> tree_leaf_deletion_matches(
    int n, std::span<const std::pair<int, int>> tree, std::span<const std::pair<int, int>> smaller)
{
    detail::check_tree_shape_size(n);
    if (n < 2)
    {
        throw std::invalid_argument("tree_leaf_deletion_matches: at least two vertices required");
    }
    std::vector<int> parents;
    const auto a = detail::TreeShapeRoots(n, tree).append_parents(parents);
    const auto b = detail::TreeShapeRoots(n - 1, smaller).append_parents(parents);
    // 子を分類順に受け取る。初めは offset[p+1] が親 p の書き込み位置、
    // 全て書いた後は [offset[p], offset[p+1]) が子の範囲になる。
    const int size = static_cast<int>(parents.size());
    std::vector<int> offset(size + 2), child(size);
    for (const int p : parents)
    {
        if (p != -1)
        {
            ++offset[p + 2];
        }
    }
    for (int i = 1; i <= size; ++i)
    {
        offset[i] += offset[i - 1];
    }
    const auto classes = detail::classify_rooted_subtrees(parents, [&](int v, int p)
    {
        child[offset[p + 1]++] = v;
    }).class_id;
    const auto children = [&](int v)
    {
        return std::span<const int>(child).subspan(offset[v], offset[v + 1] - offset[v]);
    };

    std::vector<bool> matching(n);
    std::vector<std::pair<int, int>> pending;
    for (int x : a)
    {
        for (int y : b)
        {
            pending.emplace_back(x, y);
            while (!pending.empty())
            {
                const auto [u, v] = pending.back();
                pending.pop_back();
                const auto difference = detail::tree_child_difference(children(u), children(v), classes);
                if (!difference)
                {
                    continue;
                }
                for (int child : children(u))
                {
                    if (classes[child] == difference->extra_class)
                    {
                        if (difference->missing == -1)
                        {
                            matching[child % n] = true;
                        }
                        else
                        {
                            pending.emplace_back(child, difference->missing);
                        }
                    }
                }
            }
        }
    }
    std::vector<int> result;
    for (int v = 0; v < n; ++v)
    {
        if (matching[v])
        {
            result.push_back(v);
        }
    }
    return result;
}

#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
