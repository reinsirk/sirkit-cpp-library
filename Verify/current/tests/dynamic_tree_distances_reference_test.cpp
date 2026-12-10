// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Dynamic_Tree_Distances.cpp"

#include <array>
#include <cassert>
#include <limits>
#include <random>
#include <vector>

namespace
{
using Edge = sirkit::DynamicTreeDistanceEdge<>;

std::optional<std::int64_t> brute(int n, const std::vector<Edge> &edges, int start, int target)
{
    std::vector<std::optional<std::int64_t>> result(n);
    std::vector<int> pending{start};
    result[start] = 0;
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        const int u = pending[i];
        for (const auto &[a, b, weight] : edges)
        {
            if (u != a && u != b)
            {
                continue;
            }
            const int v = u == a ? b : a;
            if (!result[v])
            {
                result[v] = *result[u] + weight;
                pending.push_back(v);
            }
        }
    }
    return result[target];
}
} // namespace

static void check_vertex_sums()
{
    using Weight = std::int64_t;
    using VertexSums = sirkit::DynamicTreeVertexSums<Weight>;
    std::mt19937 random(591743);
    for (int trial = 0; trial < 400; ++trial)
    {
        const int n = 1 + random() % 36;
        std::vector<std::pair<int, int>> edges;
        std::vector<std::vector<int>> adjacency(n);
        std::vector<Weight> weights(n);
        for (int v = 0; v < n; ++v)
        {
            weights[v] = static_cast<int>(random() % 101) - 50;
            if (v != 0 && random() % 4 != 0)
            {
                const int p = random() % v;
                edges.emplace_back(v, p);
                adjacency[v].push_back(p);
                adjacency[p].push_back(v);
            }
        }
        sirkit::DynamicTreeVertexSums sums(weights, edges, random() % n);
        assert(sums.size() == static_cast<std::size_t>(n));
        for (int i = 0; i < 100; ++i)
        {
            const int start = random() % n, target = random() % n;
            const auto amount = static_cast<int>(random() % 101) - 50;
            weights[start] += amount;
            sums.add_weight(start, amount);
            assert(sums.weight(start) == weights[start]);

            std::vector<std::optional<Weight>> value(n);
            std::vector<int> pending{start};
            value[start] = weights[start];
            for (std::size_t next = 0; next < pending.size(); ++next)
            {
                const int vertex = pending[next];
                for (const int neighbor : adjacency[vertex])
                {
                    if (!value[neighbor])
                    {
                        value[neighbor] = *value[vertex] + weights[neighbor];
                        pending.push_back(neighbor);
                    }
                }
            }
            assert(sums.path_sum(start, target) == value[target]);
        }
    }
    const std::array edge{std::pair{0, 1}};
    const std::array<Weight, 2> weights{std::numeric_limits<Weight>::max(), 1};
    VertexSums sums(weights, edge);
    assert(sums.path_sum(0, 1) == std::numeric_limits<Weight>::min());
    VertexSums copy({}, {});
    copy = sums;
    copy.add_weight(0, 1);
    assert(copy.weight(0) == std::numeric_limits<Weight>::min());
    assert(sums.weight(0) == std::numeric_limits<Weight>::max());
    auto moved = std::move(copy);
    assert(copy.size() == 0);
    assert(moved.path_sum(0, 1) == std::numeric_limits<Weight>::min() + 1);

    const std::array<std::int16_t, 2> short_weights{32767, 1};
    sirkit::DynamicTreeVertexSums<std::int16_t> narrow(short_weights, edge);
    assert(narrow.path_sum(0, 1) == -32768);
    narrow.add_weight(1, -2);
    assert(narrow.path_sum(1, 0) == 32766);
#ifndef SKIP_RUNTIME_CHECKS
    bool rejected = false;
    try
    {
        sums.add_weight(-1, 5);
    }
    catch (const std::out_of_range &)
    {
        rejected = true;
    }
    assert(rejected && sums.weight(0) == std::numeric_limits<Weight>::max());
#endif
}

static void check_vertex_sum_rmq()
{
    constexpr int kVertices = 193;
    std::vector<std::int64_t> weights(kVertices, 1);
    std::vector<std::pair<int, int>> edges{{0, 1}};
    for (int vertex = 2; vertex < kVertices; ++vertex)
    {
        edges.emplace_back(1, vertex);
    }
    sirkit::DynamicTreeVertexSums sums(weights, edges);
    sums.add_weight(1, 4);
    sums.add_weight(65, 9);
    // The leaves are visited in reverse label order. These pairs span one, two, or several RMQ blocks.
    assert(sums.path_sum(192, 191) == 7);
    assert(sums.path_sum(169, 145) == 7);
    assert(sums.path_sum(192, 65) == 16);
    assert(sums.path_sum(65, 0) == 16);

#ifndef SKIP_RUNTIME_CHECKS
    const auto rejects_root = [&](std::span<const std::int64_t> values, int root)
    {
        try
        {
            const sirkit::DynamicTreeVertexSums<std::int64_t> bad(values, {}, root);
        }
        catch (const std::out_of_range &)
        {
            return true;
        }
        return false;
    };
    assert(rejects_root({}, 1));
    assert(rejects_root(weights, -1));
    assert(rejects_root(weights, kVertices));
    try
    {
        edges.emplace_back(0, 1);
        const sirkit::DynamicTreeVertexSums bad(weights, edges);
        assert(false);
    }
    catch (const std::invalid_argument &)
    {
    }
#endif
}

int main()
{
    check_vertex_sums();
    check_vertex_sum_rmq();
    const sirkit::DynamicTreeDistances<> empty(0, {});
    assert(empty.size() == 0 && empty.edge_count() == 0);
    sirkit::DynamicTreeDistances<> one(1, {});
    assert(one.distance(0, 0) == 0 && one.root_distance(0) == 0);

    std::mt19937 rng(125805);
    for (int trial = 0; trial < 750; ++trial)
    {
        const int n = 1 + rng() % 28;
        const int root = rng() % n;
        std::vector<Edge> edges;
        for (int v = 1; v < n; ++v)
        {
            if (rng() % 5 != 0)
            {
                const auto p = static_cast<int>(rng() % v);
                const int weight = static_cast<int>(rng() % 2001) - 1000;
                if (rng() % 2 == 0)
                {
                    edges.push_back({p, v, weight});
                }
                else
                {
                    edges.push_back({v, p, weight});
                }
            }
        }
        sirkit::DynamicTreeDistances<> paths(n, edges, root);
        assert(paths.size() == static_cast<std::size_t>(n) && paths.edge_count() == edges.size());
        for (int i = 0; i < 70; ++i)
        {
            if (!edges.empty() && rng() % 3 == 0)
            {
                const auto id = rng() % edges.size();
                const auto w = static_cast<int>(rng() % 2001) - 1000;
                paths.set_weight(id, w);
                edges[id].weight = w;
                assert(paths.weight(id) == w);
            }
            const int u = rng() % n, v = rng() % n;
            auto expected = brute(n, edges, root, u);
            for (int r = 0; !expected && r < n; ++r)
            {
                expected = brute(n, edges, r, u);
            }
            assert(expected && paths.root_distance(u) == expected);
            assert(paths.distance(u, v) == brute(n, edges, u, v));
        }
    }

    constexpr auto kMax = std::numeric_limits<std::int64_t>::max();
    constexpr auto kMin = std::numeric_limits<std::int64_t>::min();
    const std::array high{Edge{0, 1, kMax}, Edge{1, 2, 1}, Edge{2, 3, -1}};
    sirkit::DynamicTreeDistances<> paths(4, high);
    assert(paths.root_distance(2) == kMin && paths.distance(2, 3) == -1);
    assert(paths.distance(0, 3) == kMax);
    auto copy = paths;
    copy.set_weight(0, kMin);
    assert(copy.distance(0, 3) == kMin && paths.distance(0, 3) == kMax);

    using NarrowEdge = sirkit::DynamicTreeDistanceEdge<std::int16_t>;
    const std::array narrow{NarrowEdge{0, 1, 32767}, NarrowEdge{1, 2, 2}};
    sirkit::DynamicTreeDistances<std::int16_t> small(3, narrow);
    assert(small.distance(0, 2) == -32767);
    small.set_weight(0, -32768);
    assert(small.distance(0, 2) == -32766);

    // 同じ翻訳単位でも公開のFenwick APIをそのまま使える。
    sirkit::fenwick_tree<std::uint64_t> fenwick(2);
    fenwick.set(1, 4);
    assert(fenwick.get(1) == 4 && fenwick.sum(0, 2) == 4);

#ifndef SKIP_RUNTIME_CHECKS
    int rejected = 0;
    try
    {
        (void)paths.weight(3);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    try
    {
        paths.set_weight(3, 0);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    try
    {
        (void)paths.root_distance(-1);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    try
    {
        (void)paths.distance(0, 4);
    }
    catch (const std::out_of_range &)
    {
        ++rejected;
    }
    assert(rejected == 4);
#endif
}
