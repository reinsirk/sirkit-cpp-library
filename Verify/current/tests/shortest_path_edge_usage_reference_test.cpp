// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Shortest_Path_Edge_Usage.cpp"

#include <array>
#include <cassert>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using Edge = sirkit::ShortestPathEdge;
using Use = sirkit::ShortestPathEdgeUse;

struct EveryMinimum
{
    std::optional<std::uint64_t> distance;
    std::vector<bool> seen;
    std::vector<bool> necessary;
};

void enumerate(const std::vector<Edge> &edges, int from, int target, bool undirected,
               unsigned visited, std::uint64_t mask, std::uint64_t weight, EveryMinimum &paths)
{
    if (from == target)
    {
        if (!paths.distance || weight < *paths.distance)
        {
            paths.distance = weight;
            for (std::size_t id = 0; id < edges.size(); ++id)
            {
                paths.seen[id] = paths.necessary[id] = ((mask >> id) & 1) != 0;
            }
        }
        else if (weight == *paths.distance)
        {
            for (std::size_t id = 0; id < edges.size(); ++id)
            {
                const bool uses_edge = ((mask >> id) & 1) != 0;
                paths.seen[id] = paths.seen[id] || uses_edge;
                paths.necessary[id] = paths.necessary[id] && uses_edge;
            }
        }
        return;
    }
    for (std::size_t id = 0; id < edges.size(); ++id)
    {
        const auto &[u, v, length] = edges[id];
        int next = -1;
        if (u == from)
        {
            next = v;
        }
        else if (undirected && v == from)
        {
            next = u;
        }
        if (next != -1 && !(visited & (1U << next)) && length <= std::numeric_limits<std::uint64_t>::max() - weight)
        {
            enumerate(edges, next, target, undirected, visited | (1U << next),
                      mask | (std::uint64_t{1} << id), weight + length, paths);
        }
    }
}

void check_random()
{
    std::mt19937 rng(375);
    constexpr auto top = std::numeric_limits<std::uint64_t>::max();
    constexpr std::uint64_t weights[]{1, 2, 3, 4, top / 2, top / 2 + 1, top - 2, top - 1, top};
    for (int trial = 0; trial < 5000; ++trial)
    {
        const int n = 1 + static_cast<int>(rng() % 7);
        const int m = static_cast<int>(rng() % 17);
        const int source = static_cast<int>(rng() % n);
        const int target = static_cast<int>(rng() % n);
        const bool undirected = (trial % 2) != 0;
        std::vector<Edge> edges;
        for (int id = 0; id < m; ++id)
        {
            const auto u = static_cast<int>(rng() % n);
            const auto v = static_cast<int>(rng() % n);
            const auto weight = trial < 1300 ? 1 + rng() % 8 : weights[rng() % 9];
            edges.push_back({u, v, weight});
        }
        EveryMinimum paths{std::nullopt, std::vector<bool>(m), std::vector<bool>(m)};
        enumerate(edges, source, target, undirected, 1U << source, 0, 0, paths);
        const auto result = sirkit::shortest_path_edge_usage(n, edges, source, target, undirected);
        assert(result.distance == paths.distance);
        assert(result.edge_use.size() == edges.size());
        for (int id = 0; id < m; ++id)
        {
            assert(result.edge_use[id] == (paths.necessary[id] ? Use::all : paths.seen[id] ? Use::some : Use::none));
        }
    }
}

void check_boundary()
{
    constexpr auto kLimit = std::numeric_limits<std::uint64_t>::max();
    const std::array exact_limit{Edge{0, 1, kLimit - 2}, Edge{1, 3, 2}, Edge{0, 3, kLimit},
                                 Edge{1, 2, 3}, Edge{3, 0, 1}};
    const auto largest = sirkit::shortest_path_edge_usage(4, exact_limit, 0, 3);
    assert(largest.distance == kLimit);
    assert(largest.edge_use == std::vector<Use>({Use::some, Use::some, Use::some, Use::none, Use::none}));
    const std::array overflowing{Edge{0, 1, kLimit}, Edge{1, 2, 1}};
    const auto overflow = sirkit::shortest_path_edge_usage(3, overflowing, 0, 2);
    assert(!overflow.distance);
    assert(overflow.edge_use == std::vector<Use>(2, Use::none));

    const std::array parallel{Edge{2, 1, 5}, Edge{2, 1, 5}, Edge{1, 0, 6}, Edge{2, 2, 1}};
    const auto tie = sirkit::shortest_path_edge_usage(3, parallel, 0, 2, true);
    assert(tie.distance == 11);
    assert(tie.edge_use == std::vector<Use>({Use::some, Use::some, Use::all, Use::none}));
    const auto empty = sirkit::shortest_path_edge_usage(3, parallel, 1, 1);
    assert(empty.distance == 0 && empty.edge_use == std::vector<Use>(4, Use::none));
    assert(!sirkit::shortest_path_edge_usage(2, {}, 0, 1).distance);
}

void check_settlement_order()
{
    // 最初の暫定距離20を2に更新する。終点と同距離の頂点5は中継できない。
    const std::array stale{Edge{0, 1, 20}, Edge{0, 2, 1}, Edge{2, 1, 1}, Edge{1, 3, 3},
                           Edge{3, 4, 50}, Edge{0, 4, 60}, Edge{0, 5, 55}, Edge{5, 4, 1}};
    const auto route = sirkit::shortest_path_edge_usage(6, stale, 0, 4);
    assert(route.distance == 55);
    assert(route.edge_use == std::vector<Use>({Use::none, Use::all, Use::all, Use::all, Use::all,
                                              Use::none, Use::none, Use::none}));

    // 並列の最短辺を経由する場合も、最大値ちょうどの最短距離を扱う。
    constexpr auto top = std::numeric_limits<std::uint64_t>::max();
    const std::array exact{Edge{0, 1, top}, Edge{0, 2, top - 1}, Edge{2, 1, 1},
                           Edge{0, 2, top - 1}, Edge{0, 1, top}, Edge{2, 1, 2}};
    const auto tie = sirkit::shortest_path_edge_usage(3, exact, 0, 1);
    assert(tie.distance == top);
    assert(tie.edge_use == std::vector<Use>({Use::some, Use::some, Use::some,
                                            Use::some, Use::some, Use::none}));
    const std::array one{Edge{1, 0, top}};
    const auto unique = sirkit::shortest_path_edge_usage(2, one, 0, 1, true);
    assert(unique.distance == top && unique.edge_use == std::vector<Use>{Use::all});

    // 終点への暫定距離が小さくなると、更新前の候補数は残らない。
    const std::array improved{Edge{0, 3, 7}, Edge{0, 3, 7}, Edge{0, 2, 1},
                              Edge{2, 3, 3}, Edge{2, 1, 3}, Edge{1, 3, 1}};
    const auto shorter = sirkit::shortest_path_edge_usage(4, improved, 0, 3);
    assert(shorter.distance == 4);
    assert(shorter.edge_use == std::vector<Use>({Use::none, Use::none, Use::all,
                                                Use::all, Use::none, Use::none}));
}

void check_many_paths()
{
    // 2^96 通りの最短路。各段で合流した直後の辺だけが必須。
    constexpr int layers = 96;
    std::vector<Edge> edges;
    for (int i = 0; i < 4 * layers; i += 4)
    {
        edges.push_back({i, i + 1, 1});
        edges.push_back({i, i + 2, 1});
        edges.push_back({i + 1, i + 3, 1});
        edges.push_back({i + 2, i + 3, 1});
        edges.push_back({i + 3, i + 4, 2});
    }
    for (bool both : {false, true})
    {
        if (both)
        {
            for (std::size_t i = 0; i < edges.size(); i += 2)
            {
                std::swap(edges[i].from, edges[i].to);
            }
        }
        const auto result = sirkit::shortest_path_edge_usage(4 * layers + 1, edges, 0, 4 * layers, both);
        assert(result.distance == 4 * layers);
        for (std::size_t id = 0; id < edges.size(); ++id)
        {
            assert(result.edge_use[id] == (id % 5 == 4 ? Use::all : Use::some));
        }
    }
}

void check_shared_distances()
{
    // 他の最短路ライブラリに同梱する距離計算も従来どおりに使える。
    constexpr auto top = std::numeric_limits<std::uint64_t>::max();
    sirkit::detail::ShortestPathAdjacency graph(6);
    graph[0] = {{10, 1}, {1, 2}};
    graph[2] = {{1, 1}, {3, 3}};
    graph[1] = {{2, 3}};
    graph[3] = {{top - 4, 4}};
    graph[4] = {{1, 5}};
    const auto distances = sirkit::detail::shortest_path_edge_distances(graph, 0);
    assert(distances == std::vector<std::optional<std::uint64_t>>({0, 2, 1, 4, top, std::nullopt}));
}

#ifndef SKIP_RUNTIME_CHECKS
template<class Exception, class Operation>
void must_throw(Operation operation)
{
    bool caught = false;
    try
    {
        operation();
    }
    catch (const Exception &)
    {
        caught = true;
    }
    assert(caught);
}

void check_invalid_inputs()
{
    for (const auto &[source, target] : {std::pair{-1, 0}, std::pair{2, 0}, std::pair{0, -1}, std::pair{0, 2}})
    {
        must_throw<std::out_of_range>([&] { static_cast<void>(sirkit::shortest_path_edge_usage(2, {}, source, target)); });
    }
    for (const Edge &edge : {Edge{-1, 0, 1}, Edge{2, 0, 1}, Edge{0, -1, 1}, Edge{0, 2, 1}})
    {
        must_throw<std::out_of_range>([&] { static_cast<void>(sirkit::shortest_path_edge_usage(2, {&edge, 1}, 0, 1)); });
    }
    const std::array bad_tail{Edge{0, 1, 1}, Edge{1, 2, 0}};
    must_throw<std::invalid_argument>([&] { static_cast<void>(sirkit::shortest_path_edge_usage(3, bad_tail, 0, 0)); });
    must_throw<std::invalid_argument>([&] { static_cast<void>(sirkit::shortest_path_edge_usage(3, bad_tail, 2, 0)); });
    const std::array edges{Edge{0, 1, 0}};
    must_throw<std::invalid_argument>([&] { static_cast<void>(sirkit::shortest_path_edge_usage(2, edges, 0, 1)); });
}
#endif
} // namespace

int main(int argc, char **argv)
{
#ifndef SKIP_RUNTIME_CHECKS
    if (argc == 2 && std::string_view(argv[1]) == "invalid")
    {
        static_cast<void>(sirkit::shortest_path_edge_usage(1, {}, -1, 0));
        return 1;
    }
    check_invalid_inputs();
#endif
    static_cast<void>(argc);
    static_cast<void>(argv);
    check_boundary();
    check_settlement_order();
    check_many_paths();
    check_shared_distances();
    check_random();
}
