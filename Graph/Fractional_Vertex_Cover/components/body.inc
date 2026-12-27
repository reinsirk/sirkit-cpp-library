#ifndef SIRKIT_FRACTIONAL_VERTEX_COVER_DEFINED
#define SIRKIT_FRACTIONAL_VERTEX_COVER_DEFINED

struct FractionalVertexCover
{
    int twice_size;
    std::vector<int> twice_vertex, twice_edge;
};

namespace detail
{
using FractionalEdges = std::span<const std::pair<int, int>>;

// 選んだ辺の重みの合計と同じ重みで全辺を覆えれば、双方とも最適。
inline bool fractional_greedy(FractionalEdges edges, std::vector<int> &mate, FractionalVertexCover &result)
{
    int count = 0;
    for (const auto &[u, v] : edges)
    {
#ifndef SKIP_RUNTIME_CHECKS
        if (static_cast<unsigned>(u) >= mate.size() || static_cast<unsigned>(v) >= mate.size())
        {
            throw std::out_of_range("fractional vertex cover: invalid vertex");
        }
#endif
        if (mate[u] < 0 && mate[v] < 0)
        {
            mate[u] = v;
            mate[v] = u;
            count += 1 + (u != v);
        }
    }
    result.twice_size = count;
    auto &cover = result.twice_vertex;
    cover.resize(mate.size());
    for (std::size_t i = 0; i < mate.size(); ++i)
    {
        cover[i] = mate[i] >= 0;
    }
    if (count == static_cast<int>(mate.size()))
    {
        return true;
    }
    bool changed = false;
    for (const auto &[u, v] : edges)
    {
        const int sum = cover[u] + cover[v];
        if (sum < 2)
        {
            if (sum == 0)
            {
                return false;
            }
            const int t = cover[u] ? u : v;
            if (mate[t] == t)
            {
                return false;
            }
            cover[t] = 2; // 対応相手から重みを移し、2頂点の合計を保つ。
            cover[mate[t]] = 0;
            changed = true;
        }
    }
    if (changed)
    {
        for (const auto &[u, v] : edges)
        {
            if (cover[u] + cover[v] < 2)
            {
                return false;
            }
        }
    }
    return true;
}

// 次数1の頂点 u では隣の v と辺 uv に重み1を割り当て、両端を取り除く。
inline void fractional_remove_leaves(FractionalEdges edges, std::vector<std::size_t> &degree,
                                     std::vector<int> &mate, FractionalVertexCover &result)
{
    const auto n = mate.size();
    std::vector<int> leaves;
    leaves.reserve(n);
    for (int u = 0; u < static_cast<int>(n); ++u)
    {
        if (degree[u] == 1)
        {
            leaves.push_back(u);
        }
    }
    if (leaves.empty())
    {
        return;
    }
    std::vector<std::size_t> start(n + 1);
    std::size_t total = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        total += degree[i];
        start[i] = total;
    }
    start[n] = total;
    std::vector<int> to(edges.size() * 2);
    for (const auto &[u, v] : edges)
    {
        to[--start[u]] = v;
        to[--start[v]] = u;
    }
    while (!leaves.empty())
    {
        const int u = leaves.back();
        leaves.pop_back();
        if (degree[u] == 0)
        {
            continue;
        }
        auto i = start[u]; // 次数が1なので、まだ残っている隣が一つだけある。
        while (degree[to[i]] == 0)
        {
            ++i;
        }
        const int v = to[i];
        degree[u] = degree[v] = 0;
        mate[u] = v;
        mate[v] = u;
        result.twice_vertex[v] = 2;
        result.twice_size += 2;
        for (auto j = start[v]; j < start[v + 1]; ++j)
        {
            const int w = to[j];
            if (degree[w] != 0 && --degree[w] == 1)
            {
                leaves.push_back(w);
            }
        }
    }
}

// 孤立点と閉路だけなら各辺の重みは1/2。一般の場合は次数1の頂点から順に解を確定する。
inline void fractional_reduce(FractionalEdges edges, std::vector<int> &mate, FractionalVertexCover &result,
                              bool restore)
{
    const auto n = mate.size();
    std::vector<std::size_t> degree(n);
    for (const auto &[u, v] : edges)
    {
        ++degree[u];
        ++degree[v];
    }
    auto &cover = result.twice_vertex;
    if (std::all_of(degree.begin(), degree.end(), [](std::size_t d) { return d == 0 || d == 2; }))
    {
        result.twice_size = static_cast<int>(edges.size());
        if (restore)
        {
            for (std::size_t u = 0; u < n; ++u)
            {
                cover[u] = degree[u] != 0;
            }
            result.twice_edge.assign(edges.size(), 1);
        }
        return;
    }
    std::fill(mate.begin(), mate.end(), -1);
    std::fill(cover.begin(), cover.end(), 0);
    result.twice_size = 0;
    fractional_remove_leaves(edges, degree, mate, result);
    std::vector<int> active; // 残った頂点だけに番号を振り直す。
    active.reserve(n);
    std::vector<int> index(n, -1);
    for (int u = 0; u < static_cast<int>(n); ++u)
    {
        if (degree[u] != 0)
        {
            index[u] = static_cast<int>(active.size());
            active.push_back(u);
        }
    }
    if (active.empty())
    {
        return;
    }
    const int k = static_cast<int>(active.size());
    BipartiteMatching matching(k, k);
    for (const int u : active)
    {
        matching.reserve_neighbors(index[u], degree[u]);
    }
    for (auto it = edges.rbegin(); it != edges.rend(); ++it)
    {
        const auto [a, b] = *it;
        const int u = index[a], v = index[b];
        if (u >= 0 && v >= 0)
        {
            matching.add_edge(u, v);
            if (u != v)
            {
                matching.add_edge(v, u);
            }
        }
    }
    result.twice_size += matching.solve();
    if (restore)
    {
        for (const auto &[u, v] : matching.pairs())
        {
            mate[active[u]] = active[v];
        }
        const auto selected = matching.min_vertex_cover();
        for (const int u : selected.left)
        {
            ++cover[active[u]];
        }
        for (const int v : selected.right)
        {
            ++cover[active[v]];
        }
    }
}

inline FractionalVertexCover fractional_solve(int n, FractionalEdges edges, bool restore)
{
    FractionalVertexCover result{};
    constexpr int small = 4096; // 対応と被覆の作業配列が合計32 KiB以内となる目安。
    if (!restore && n > small && edges.size() > static_cast<std::size_t>(n) + n / 2)
    {
        std::vector<std::pair<int, int>> arcs;
        arcs.reserve(2 * edges.size());
        for (auto it = edges.rbegin(); it != edges.rend(); ++it)
        {
            const auto [u, v] = *it;
            arcs.emplace_back(u, v);
            if (u != v)
            {
                arcs.emplace_back(v, u);
            }
        }
        result.twice_size = static_cast<int>(BipartiteMatching::maximum_pairs(n, n, arcs).size());
        return result;
    }
    std::vector<int> mate(n, -1);
    if (!fractional_greedy(edges, mate, result))
    {
        fractional_reduce(edges, mate, result, restore);
    }
    if (!restore || !result.twice_edge.empty())
    {
        return result;
    }
    result.twice_edge.resize(edges.size());
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        const auto [u, v] = edges[i];
        if (mate[u] == v) // 対応を一度だけ使い、自己ループや多重辺での重複を防ぐ。
        {
            ++result.twice_edge[i];
            mate[u] = -1;
        }
        if (mate[v] == u)
        {
            ++result.twice_edge[i];
            mate[v] = -1;
        }
    }
    return result;
}
} // namespace detail

inline FractionalVertexCover minimum_fractional_vertex_cover(int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("minimum_fractional_vertex_cover: negative vertex count");
    }
    return detail::fractional_solve(n, edges, true);
}

inline int fractional_vertex_cover_twice_size(int n, std::span<const std::pair<int, int>> edges)
{
    if (n < 0)
    {
        throw std::length_error("fractional_vertex_cover_twice_size: negative vertex count");
    }
    if (edges.empty())
    {
        return 0;
    }
    return detail::fractional_solve(n, edges, false).twice_size;
}

#endif
} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
