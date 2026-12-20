#ifndef SIRKIT_BIPARTITE_MATCHING_ANALYSIS_DEFINED
#define SIRKIT_BIPARTITE_MATCHING_ANALYSIS_DEFINED

enum class BipartiteEdgeRole : std::uint8_t
{
    forbidden,
    optional,
    mandatory,
};

struct BipartiteMatchingAnalysis
{
    int matching_size = 0;
    std::vector<BipartiteEdgeRole> edge_role;
    std::vector<bool> left_can_be_free, right_can_be_free;
};

namespace detail
{
// 葉から親へ「この辺を使わずに自分を空けられるか」を伝える。
// 全辺が消えたときだけ結果を確定する。平行辺を含む閉路が残れば一般解法に戻る。
inline bool analyze_matching_forest(int left, int right, std::span<const std::pair<int, int>> edges,
                                    BipartiteMatchingAnalysis &result)
{
    struct State
    {
        int degree = 0, edge_xor = 0, offers = 0;
    };
    const int n = left + right;
    std::vector<State> state(n);
    const int m = static_cast<int>(edges.size()); // 呼び出し側で m < n を確認済み
    for (int id = 0; id < m; ++id)
    {
        const auto [u, v] = edges[id];
#ifndef SKIP_RUNTIME_CHECKS
        if (u < 0 || u >= left || v < 0 || v >= right)
        {
            throw std::out_of_range("bipartite matching analysis: vertex");
        }
#endif
        ++state[u].degree;
        ++state[left + v].degree;
        state[u].edge_xor ^= id;
        state[left + v].edge_xor ^= id;
    }
    std::vector<int> order;
    order.reserve(n);
    for (int u = 0; u < n; ++u)
    {
        if (state[u].degree == 1) order.push_back(u);
    }
    auto other = [&](int u, int id) {
        const auto [a, b] = edges[id];
        return u == a ? left + b : a;
    };
    int size = 0;
    std::size_t removed = 0;
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const int u = order[i];
        if (state[u].degree == 0) continue; // 成分の最後の辺は片側からだけ処理する
        order[removed++] = u;
        const int id = state[u].edge_xor;
        const int v = other(u, id);
        auto &parent = state[v];
        parent.edge_xor ^= id;
        if (--parent.degree == 1) order.push_back(v);
        // 親にとって最初の候補だけが部分木の最大本数を1増やす。
        if (state[u].offers == 0)
        {
            if (parent.offers == 0) ++size;
            ++parent.offers;
        }
    }
    if (removed != edges.size()) return false;

    result.matching_size = size;
    result.edge_role.resize(removed);
    while (removed != 0)
    {
        const int u = order[--removed];
        const int id = state[u].edge_xor;
        const bool up = state[u].offers == 0;
        const bool down = state[other(u, id)].offers == static_cast<int>(up);
        state[u].offers += down;
        result.edge_role[id] = up && down ? BipartiteEdgeRole::mandatory
                             : up || down ? BipartiteEdgeRole::optional
                                          : BipartiteEdgeRole::forbidden;
    }
    result.left_can_be_free.resize(left);
    result.right_can_be_free.resize(right);
    for (int u = 0; u < left; ++u) result.left_can_be_free[u] = state[u].offers == 0;
    for (int v = 0; v < right; ++v) result.right_can_be_free[v] = state[left + v].offers == 0;
    return true;
}

inline std::vector<bool> matching_reachability(
    const Graph &arcs, std::span<const int> matching, int offset)
{
    std::vector<bool> reached(arcs.size());
    std::vector<int> pending;
    pending.reserve(arcs.size());
    for (std::size_t i = 0; i < matching.size(); ++i)
    {
        if (matching[i] == -1)
        {
            const int vertex = offset + static_cast<int>(i);
            reached[vertex] = true;
            pending.push_back(vertex);
        }
    }
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        for (const int vertex : arcs[pending[i]])
        {
            if (!reached[vertex])
            {
                reached[vertex] = true;
                pending.push_back(vertex);
            }
        }
    }
    return reached;
}
} // namespace detail

inline BipartiteMatchingAnalysis analyze_bipartite_matching(
    int left, int right, std::span<const std::pair<int, int>> edges)
{
    if (left < 0 || right < 0)
    {
        throw std::invalid_argument("bipartite matching analysis: negative side size");
    }
    if (left > std::numeric_limits<int>::max() - right)
    {
        throw std::length_error("bipartite matching analysis: too many vertices");
    }
    const int n = left + right;
    BipartiteMatchingAnalysis result;
    if (edges.size() < static_cast<std::size_t>(n) && detail::analyze_matching_forest(left, right, edges, result))
    {
        return result;
    }
    std::vector<int> left_matches(left, -1), right_matches(right, -1);
    for (auto [u, v] : BipartiteMatching::maximum_pairs(left, right, edges))
    {
        left_matches[u] = v;
        right_matches[v] = u;
        ++result.matching_size;
    }

    Graph arcs(n), reverse(n);
    SccGraph strongly_connected(n);
    strongly_connected.reserve_edges(edges.size());
    std::vector<bool> chosen(edges.size()), has_chosen(left);
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto [u, right_index] = edges[id];
        const int v = left + right_index;
        chosen[id] = left_matches[u] == right_index && !has_chosen[u];
        if (chosen[id])
        {
            has_chosen[u] = true;
        }
        const auto [from, to] = chosen[id] ? std::pair{v, u} : std::pair{u, v};
        arcs[from].push_back(to);
        reverse[to].push_back(from);
        strongly_connected.add_edge(from, to);
    }
    strongly_connected.build();
    const auto &component = strongly_connected.ids();
    const auto from_free_left = detail::matching_reachability(arcs, left_matches, 0);
    const auto to_free_right = detail::matching_reachability(reverse, right_matches, left);
    result.left_can_be_free.assign(from_free_left.begin(), from_free_left.begin() + left);
    result.right_can_be_free.assign(to_free_right.begin() + left, to_free_right.end());

    result.edge_role.reserve(edges.size());
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto [u, right_index] = edges[id];
        const int v = left + right_index;
        const auto [from, to] = chosen[id] ? std::pair{v, u} : std::pair{u, v};
        // 最大マッチング間の差は、交互閉路か未対応頂点を移す交互路。
        const bool exchangeable = component[u] == component[v] || from_free_left[from] || to_free_right[to];
        result.edge_role.push_back(exchangeable ? BipartiteEdgeRole::optional
                                   : chosen[id] ? BipartiteEdgeRole::mandatory
                                                : BipartiteEdgeRole::forbidden);
    }
    return result;
}
#endif

} // namespace sirkit
// SIRKIT_NAMESPACE_CLOSE_V1
// SIRKIT_NAMESPACE_END_V1
