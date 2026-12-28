#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

#ifndef SIRKIT_WEIGHTED_ANTICHAIN_DEFINED
#define SIRKIT_WEIGHTED_ANTICHAIN_DEFINED

struct WeightedAntichain
{
    std::int64_t weight = 0;
    std::vector<int> vertices;
};

namespace detail::weighted_antichain
{
constexpr std::uint64_t barrier = std::uint64_t{1} << 63;
inline void check_size(std::size_t n, std::size_t m)
{
    constexpr std::size_t limit = std::numeric_limits<int>::max() - 2;
    if (n > limit / 3 || m > limit - 3 * n)
    {
        throw std::length_error("maximum_weight_antichain: too large");
    }
}
inline void add(std::int64_t &sum, std::int64_t x)
{
    if (x > std::numeric_limits<std::int64_t>::max() - sum)
    {
        throw std::overflow_error("maximum_weight_antichain: sum");
    }
    sum += x;
}
// 密な DAG だけ、推移的な辺を除く。行は終点の小さい順に調べ、
// ある終点を残したら、そこから届く頂点を候補から外す。
inline void prune(Graph &graph, std::size_t budget)
{
    const int n = static_cast<int>(graph.size());
    const int words = (n + 63) / 64;
    if (budget < 4 * graph.size() || std::size_t(words) > (budget / graph.size()) * 2)
    {
        return;
    }
    std::vector<std::uint64_t> reach(std::size_t(words) * n);
    std::vector<std::uint64_t> todo(words);
    for (int i = n - 1; i >= 0; --i)
    {
        auto row = reach.data() + std::size_t(words) * i;
        for (int j : graph[i])
        {
            todo[j / 64] |= std::uint64_t{1} << (j % 64);
        }
        graph[i].clear();
        for (int k = i / 64; k < words; ++k)
        {
            auto bits = std::exchange(todo[k], 0);
            while ((bits & ~row[k]) != 0)
            {
                const int j = k * 64 + std::countr_zero(bits & ~row[k]);
                graph[i].push_back(j);
                row[k] |= std::uint64_t{1} << (j % 64);
                if (!graph[j].empty())
                {
                    const auto other = reach.data() + std::size_t(words) * j;
                    for (int l = k; l < words; ++l)
                    {
                        row[l] |= other[l];
                    }
                }
            }
        }
    }
}
// 各成分の入次数または出次数が高々 1 なら、逆向きも許せば森になる。
// 子側から最適値を集め、親を選ぶ方がよい場合は子孫をすべて外す。
inline void forest(const Graph &graph, std::vector<int> &best, const std::vector<std::int64_t> &w, bool upward)
{
    const int n = static_cast<int>(graph.size());
    std::vector<int> parent(n, -1);
    for (int i = 0; i < n; ++i)
    {
        for (int j : graph[i])
        {
            if (upward)
            {
                parent[i] = j;
            }
            else
            {
                parent[j] = i;
            }
        }
    }
    std::vector<std::int64_t> cost(n);
    const auto order = [=](int k)
    {
        return upward ? k : n - 1 - k;
    };
    for (int k = 0; k < n; ++k)
    {
        const int v = order(k);
        if (w[v] > cost[v])
        {
            cost[v] = w[v];
        }
        else
        {
            best[v] = -1;
        }
        if (parent[v] >= 0)
        {
            add(cost[parent[v]], cost[v]);
        }
    }
    for (int k = n; k > 0; --k)
    {
        const int v = order(k - 1);
        if (parent[v] >= 0 && best[parent[v]] != -1)
        {
            best[v] = -2;
        }
    }
}

inline void optimize(Graph graph, std::vector<int> &best, std::vector<std::int64_t> &w)
{
    const int c = static_cast<int>(w.size());
    std::vector<int> degree(c);
    bool downward = true, upward = true;
    int consecutive = 0, edges = 0;
    for (int i = 0; i < c; ++i)
    {
        if (graph[i].size() > 1)
        {
            upward = false;
        }
        for (int j : graph[i])
        {
            ++edges;
            consecutive += (j == i + 1);
            if (++degree[j] > 1)
            {
                downward = false;
            }
        }
    }
    if (consecutive == c - 1)
    {
        const auto idx = std::max_element(w.begin(), w.end()) - w.begin();
        for (int i = 0; i < c; ++i)
        {
            if (i != idx)
            {
                best[i] = -1;
            }
        }
        return;
    }
    if (upward || downward)
    {
        forest(graph, best, w, upward);
        return;
    }
    // 合計が 64 ビットを超え得るときだけ、重みの単位を大きくできるか調べる。
    // 出力の和は元の重みで計算する。
    if (static_cast<std::uint64_t>(*std::max_element(w.begin(), w.end())) > std::numeric_limits<std::uint64_t>::max() / w.size())
    {
        std::int64_t unit = 0;
        for (auto weight : w)
        {
            unit = std::gcd(unit, weight);
            if (unit == 1)
            {
                break;
            }
        }
        if (unit > 1)
        {
            for (auto &weight : w)
            {
                weight /= unit;
            }
        }
    }
    // 長さ 2 の経路がなければ、推移的な辺はない。
    for (int i = 0; i < c; ++i)
    {
        if (degree[i] && !graph[i].empty())
        {
            prune(graph, edges);
            break;
        }
    }
    const int source = 2 * c, sink = source + 1;
    MaxFlowGraph<std::uint64_t> flow(sink + 1);
    flow.reserve_edges(3 * c + edges);
    // 辺1本で送れる流量を先に流し、長い増加路だけを残す。
    std::vector<std::uint64_t> into(c);
    for (int i = 0; i < c; ++i)
    {
        if (degree[i] && !graph[i].empty())
        {
            flow.add_edge(i + c, i, barrier);
        }
        std::uint64_t sent = 0;
        for (int j : graph[i])
        {
            const auto amount = std::min(static_cast<std::uint64_t>(w[i]) - sent, static_cast<std::uint64_t>(w[j]) - into[j]);
            int id = flow.add_edge(i, j + c, barrier);
            if (amount)
            {
                flow.change_edge(id, barrier, amount);
                sent += amount;
                into[j] += amount;
            }
        }
        if (w[i] > 0)
        {
            if (!graph[i].empty())
            {
                int id = flow.add_edge(source, i, w[i]);
                flow.change_edge(id, w[i], sent);
            }
            if (degree[i])
            {
                int id = flow.add_edge(i + c, sink, w[i]);
                flow.change_edge(id, w[i], into[i]);
            }
        }
    }
    // 追加量の上限に達した回だけ続ける。総流量を整数型に収める必要はない。
    while (flow.flow(source, sink) == std::numeric_limits<std::uint64_t>::max())
    {
    }
    const auto cut = flow.min_cut(source);
    for (int i = 0; i < c; ++i)
    {
        // 出辺がない成分の左側は、正の重みなら常に始点側に置ける。
        if ((!graph[i].empty() && !cut[i]) || cut[i + c])
        {
            best[i] = -1;
        }
    }
}

}

[[nodiscard]] inline WeightedAntichain maximum_weight_antichain(
    const std::vector<std::int64_t> &weights, const std::vector<std::pair<int, int>> &edges)
{
    namespace wa = detail::weighted_antichain;
    wa::check_size(weights.size(), edges.size());
    const int n = static_cast<int>(weights.size());
    SccGraph scc(n);
    scc.reserve_edges(edges.size());
    for (auto [u, v] : edges)
    {
        scc.add_edge(u, v);
    }
    const int c = scc.build();
    const auto &id = scc.ids();
    std::vector<int> best(c, -1);
    std::vector<std::int64_t> w(c);
    for (int i = 0; i < n; ++i)
    {
        const int v = id[i];
        if (weights[i] > w[v])
        {
            best[v] = i;
            w[v] = weights[i];
        }
    }
    wa::optimize(scc.condensation(), best, w);
    WeightedAntichain ans;
    // 大容量辺を切る解なら、選んだ正の重みの総和だけで必ず上限を超える。
    for (int i = 0; i < n; ++i)
    {
        if (best[id[i]] == i)
        {
            wa::add(ans.weight, weights[i]);
            ans.vertices.push_back(i);
        }
    }
    return ans;
}
#endif
