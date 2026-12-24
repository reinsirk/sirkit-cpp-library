// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Range_Edge_Graph.cpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <queue>
#include <random>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
using Weight = std::int64_t;
constexpr Weight kInfinity = std::numeric_limits<Weight>::max();
using Matrix = std::vector<std::vector<Weight>>;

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

std::vector<Weight> distances(const sirkit::WGraph &graph, int start, std::vector<int> *updates = nullptr)
{
    std::vector<Weight> result(graph.size(), kInfinity);
    std::priority_queue<std::pair<Weight, int>, std::vector<std::pair<Weight, int>>, std::greater<>> queue;
    result[start] = 0;
    queue.emplace(0, start);
    while (!queue.empty())
    {
        const auto [value, v] = queue.top();
        queue.pop();
        if (value != result[v])
        {
            continue;
        }
        for (const auto &edge : graph[v])
        {
            assert(edge.w >= 0);
            if (value + edge.w < result[edge.to])
            {
                result[edge.to] = value + edge.w;
                if (updates)
                {
                    ++(*updates)[edge.to];
                }
                queue.emplace(result[edge.to], edge.to);
            }
        }
    }
    return result;
}

void check_exceptions()
{
    sirkit::RangeEdgeGraph empty(0);
    assert(empty.size() == 0 && empty.vertex_count() == 0 && empty.graph().empty());
    empty.add_range_edge(0, 0, 0, 0, 1);
    assert(empty.add_layer({}, {}) == 1);
    must_throw<std::length_error>([] { const sirkit::RangeEdgeGraph graph(-1); });
    sirkit::detail::check_range_edge_vertex_count(std::numeric_limits<int>::max() - 1, 1);
    sirkit::detail::check_range_edge_vertex_count(std::numeric_limits<int>::max(), 0);
    must_throw<std::length_error>([] { sirkit::detail::check_range_edge_vertex_count(std::numeric_limits<int>::max(), 1); });
    must_throw<std::length_error>([] { const sirkit::RangeEdgeGraph graph(std::numeric_limits<int>::max()); });
    constexpr auto limit = std::numeric_limits<std::size_t>::max();
    must_throw<std::length_error>([] { sirkit::detail::range_edge_capacity(limit - 1, 2, limit); });
    assert(sirkit::detail::range_edge_capacity(limit - 1, 1, limit) == limit);
    assert(sirkit::detail::range_edge_capacity(2, 3, limit) == 5);
    assert(sirkit::detail::range_edge_capacity(3, 1, limit) == 6);
    const std::array<Weight, 2> zero{}, positive{1, 1}, negative{-1, -1};
    const std::array<Weight, 2> wide{std::numeric_limits<Weight>::min(), std::numeric_limits<Weight>::max()};
    sirkit::RangeEdgeGraph graph(2);
    must_throw<std::overflow_error>([&] { graph.add_layer(wide, zero); });
    must_throw<std::overflow_error>([&] { graph.add_layer(zero, wide); });
    assert(graph.vertex_count() == 4 && graph.edges().size() == 4);
#ifndef SKIP_RUNTIME_CHECKS
    must_throw<std::invalid_argument>([&] { graph.add_layer({}, zero); });
    must_throw<std::invalid_argument>([&] { graph.add_layer(zero, {}); });
    must_throw<std::out_of_range>([&] { graph.add_edge(-1, 0, 0); });
    must_throw<std::out_of_range>([&] { graph.add_edge(0, 2, 0); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(-1, 1, 0, 2, 0); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(1, 0, 0, 2, 0); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(0, 3, 0, 2, 0); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(0, 0, -1, 2, 0); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(0, 2, 0, 2, 0, 1); });
    must_throw<std::out_of_range>([&] { graph.add_range_edge(0, 0, 0, 0, 0, limit); });
#endif
    const auto plus = graph.add_layer(positive, zero);
    const auto minus = graph.add_layer(negative, zero);
    assert(plus == 1 && minus == 2);
    must_throw<std::overflow_error>([&] { graph.add_range_edge(0, 1, 1, 2, std::numeric_limits<Weight>::max(), plus); });
    must_throw<std::overflow_error>([&] { graph.add_range_edge(0, 1, 1, 2, std::numeric_limits<Weight>::min(), minus); });
    assert(graph.vertex_count() == 8 && graph.edges().size() == 12);

    // 負の2項を先に足すと中間だけがあふれる。異符号の項は先に相殺できる。
    const std::array<Weight, 2> minimum{std::numeric_limits<Weight>::min(), std::numeric_limits<Weight>::min()};
    const auto cancel = graph.add_layer(negative, minimum);
    graph.add_range_edge(0, 1, 1, 2, std::numeric_limits<Weight>::max(), cancel);
    assert(std::get<2>(graph.edges().back()) == -2);
    const auto positive_far = graph.add_layer(positive, minimum);
    graph.add_range_edge(0, 2, 0, 2, std::numeric_limits<Weight>::max(), positive_far);
    assert(std::get<2>(graph.edges().back()) == 0);
}

// 元の頂点に着くまでの道を1本ずつ列挙し、多重辺も重みごとに照合する。
template<class Sum = Weight>
std::vector<std::tuple<int, int, Sum>> expanded_edges(const sirkit::RangeEdgeGraph &network)
{
    const auto graph = network.graph();
    assert(graph.size() == static_cast<std::size_t>(network.vertex_count()));
    std::vector<std::size_t> cursor(graph.size());
    for (const auto &[u, v, w] : network.edges())
    {
        assert(0 <= u && u < network.vertex_count() && 0 <= v && v < network.vertex_count());
        assert(cursor[u] < graph[u].size());
        const auto &e = graph[u][cursor[u]++];
        assert(e.to == v && e.w == w);
        if constexpr (std::is_unsigned_v<Sum>)
        {
            assert(w >= 0);
        }
    }
    for (std::size_t v = 0; v < graph.size(); ++v)
    {
        assert(cursor[v] == graph[v].size());
    }
    std::vector<std::tuple<int, int, Sum>> result;
    std::vector<bool> visiting(graph.size());
    for (int start = 0; start < network.size(); ++start)
    {
        auto visit = [&](auto &&self, int u, Sum distance) -> void
        {
            assert(!visiting[u]);
            visiting[u] = true;
            for (const auto &edge : graph[u])
            {
                const Sum cost = distance + static_cast<Sum>(edge.w);
                if (edge.to < network.size())
                {
                    result.emplace_back(start, edge.to, cost);
                }
                else
                {
                    self(self, edge.to, cost);
                }
            }
            visiting[u] = false;
        };
        visit(visit, start, Sum{});
    }
    std::sort(result.begin(), result.end());
    return result;
}

void check_interleaved_additions()
{
    for (int n : {1, 2, 3, 5, 8, 9})
    {
        sirkit::RangeEdgeGraph g(n);
        std::vector<Weight> d(n), a(n);
        for (int v = 0; v < n; ++v)
        {
            d[v] = (v * 7 + 3) % 11 - 5;
            a[v] = (v * 3 + 1) % 7 - 3;
        }
        std::vector<sirkit::RangeEdgeGraph::WeightedEdge> plain;
        const auto layer = g.add_layer(d, a);
        const auto add = [&](int l, int r, int left, int right, Weight w, std::size_t k)
        {
            const int vertices = g.vertex_count();
            const auto edges = g.edges().size();
            g.add_range_edge(l, r, left, right, w, k);
            assert(vertices <= g.vertex_count() && g.vertex_count() <= vertices + 2);
            if (l == r || left == right)
            {
                assert(g.vertex_count() == vertices && g.edges().size() == edges);
            }
            for (int u = l; u < r; ++u)
            {
                for (int v = left; v < right; ++v)
                {
                    const Weight extra = k == 0 ? 0 : (k == layer ? d[u] + a[v] : a[u] + d[v]);
                    plain.emplace_back(u, v, w + extra);
                }
            }
        };

        add(0, n, 0, n, -7, layer);
        add(0, n, 1, n, 2, layer);
        add(0, n, 1, n, 2, layer);
        g.add_edge(0, 0, -2);
        plain.emplace_back(0, 0, -2);
        const auto other = g.add_layer(a, d);
        for (const auto k : {layer, other, std::size_t{0}})
        {
            add(1, n, 1, n, -1, k);
            add(1, n, 0, n - 1, 4, k);
            add(1, n, 0, n - 1, 5, k);
            add(0, n - 1, 0, n - 1, 7, k);
            add(0, 1, n - 1, n, -9, k);
        }
        if (n <= 5)
        {
            for (int l = 0; l <= n; ++l)
            {
                for (int r = l; r <= n; ++r)
                {
                    for (int left = 0; left <= n; ++left)
                    {
                        for (int right = left; right <= n; ++right)
                        {
                            add(l, r, left, right, l - right, (l + r + left + right) % 3);
                        }
                    }
                }
            }
        }
        std::sort(plain.begin(), plain.end());
        const auto copy = g;
        assert(expanded_edges(copy) == plain);
        assert(expanded_edges(g) == plain);
    }
}

void check_shared_endpoints()
{
    sirkit::RangeEdgeGraph g(7);
    const auto vertices = g.vertex_count();
    const auto initial = g.edges().size();
    g.add_range_edge(0, 7, 0, 7, 3);
    assert(g.vertex_count() == vertices && g.edges().size() == initial + 1);
    const std::array<Weight, 7> plus{1, 1, 1, 1, 1, 1, 1}, zero{};
    const auto layer = g.add_layer(plus, zero);
    for (int t = 0; t < 2; ++t)
    {
        g.add_range_edge(0, 6, 1, 6, 1, layer);
    }
    const auto before = g.edges();
    const auto count = g.vertex_count();
    must_throw<std::overflow_error>([&] { g.add_range_edge(0, 6, 1, 6, kInfinity, layer); });
    must_throw<std::overflow_error>([&] { g.add_range_edge(1, 7, 0, 6, kInfinity, layer); });
    assert(g.edges() == before && g.vertex_count() == count);
    for (int i = 0; i < 64; ++i)
    {
        g.add_range_edge(0, 6, 1, 6, i, layer);
    }
    assert(g.edges().size() == before.size() + 64 && g.vertex_count() == count);
    assert(expanded_edges(g).size() == 49 + 66 * 30);
}

void check_weight_limits()
{
    // 各辺は符号付き64ビットに収まるが、元の1辺分の和は上限を1だけ超える。
    const std::array<Weight, 4> d{0, kInfinity, 0, 0}, a{};
    for (const Weight fare : {0, 1})
    {
        sirkit::RangeEdgeGraph g(4);
        const auto k = g.add_layer(d, a);
        const auto before = g.vertex_count();
        g.add_range_edge(1, 4, 1, 3, fare, k);
        assert(g.vertex_count() <= before + 2);
        std::vector<std::tuple<int, int, std::uint64_t>> plain;
        for (int u = 1; u < 4; ++u)
        {
            for (int v = 1; v < 3; ++v)
            {
                plain.emplace_back(u, v, static_cast<std::uint64_t>(d[u]) + fare);
            }
        }
        assert(expanded_edges<std::uint64_t>(g) == plain);
    }
}

// 高い運賃を出発側か到着側の各辺に載せると、同じ終点の距離を何度も更新する場合がある。
void check_transfer_relaxations()
{
    constexpr int n = 16;
    std::array<Weight, n> d{}, a{};
    for (int i = 0; i < n; ++i)
    {
        d[i] = -10 * i;
        a[i] = 10 * i;
    }

    sirkit::RangeEdgeGraph incoming(n);
    const auto forward = incoming.add_layer(d, a);
    for (int i = 1; i < 7; ++i)
    {
        incoming.add_edge(0, i, 10 * i + 7 - i);
    }
    incoming.add_range_edge(1, 7, 8, 9, 1000, forward);
    std::vector<int> updates(incoming.vertex_count());
    assert(distances(incoming.graph(), 0, &updates)[8] == 1081);
    assert(updates[8] == 1);

    sirkit::RangeEdgeGraph outgoing(n);
    const auto other = outgoing.add_layer(d, a);
    for (int i = 0; i < 8; ++i)
    {
        outgoing.add_range_edge(0, 3 + 2 * (i % 2), 9, 13 + 2 * (i % 2), 1000 - i, other);
    }
    updates.assign(outgoing.vertex_count(), 0);
    assert(distances(outgoing.graph(), 0, &updates)[9] == 1083);
    assert(updates[9] == 1);
}

void compare_directed_graphs()
{
    std::mt19937 random(20261128);
    for (int n = 1; n <= 24; ++n)
    {
        for (int trial = 0; trial < 8; ++trial)
        {
            sirkit::RangeEdgeGraph compressed(n);
            Matrix plain(n, std::vector<Weight>(n, kInfinity));
            std::vector<Weight> from(n), to(n);
            for (int v = 0; v < n; ++v)
            {
                from[v] = static_cast<Weight>(random() % 21) - 10;
                to[v] = static_cast<Weight>(random() % 21) - 10;
                plain[v][v] = 0;
            }
            const auto layer = compressed.add_layer(from, to);
            const auto zero = std::vector<Weight>(n);
            assert(compressed.add_layer(zero, zero) == layer + 1);
            for (int q = 0; q < 60; ++q)
            {
                const int i = static_cast<int>(random() % n);
                const int j = static_cast<int>(random() % n);
                if (q % 3 == 0)
                {
                    const Weight cost = random() % 80;
                    compressed.add_edge(i, j, cost);
                    plain[i][j] = std::min(plain[i][j], cost);
                }
                else
                {
                    const int i2 = static_cast<int>(random() % (n + 1));
                    const int j2 = static_cast<int>(random() % (n + 1));
                    const auto [a, b] = std::minmax(i, i2);
                    const auto [c, d] = std::minmax(j, j2);
                    const Weight base = 20 + random() % 80;
                    const bool use_layer = q % 3 == 1;
                    compressed.add_range_edge(a, b, c, d, base, use_layer ? layer : 0);
                    for (int u = a; u < b; ++u)
                    {
                        for (int v = c; v < d; ++v)
                        {
                            const Weight weight = base + (use_layer ? from[u] + to[v] : 0);
                            plain[u][v] = std::min(plain[u][v], weight);
                        }
                    }
                }
            }
            const auto topology = compressed.graph();
            assert(static_cast<int>(topology.size()) == compressed.vertex_count() && compressed.size() == n);
            for (int k = 0; k < n; ++k)
            {
                for (int i = 0; i < n; ++i)
                {
                    for (int j = 0; j < n; ++j)
                    {
                        if (plain[i][k] != kInfinity && plain[k][j] != kInfinity)
                        {
                            plain[i][j] = std::min(plain[i][j], plain[i][k] + plain[k][j]);
                        }
                    }
                }
            }
            for (int start = 0; start < n; ++start)
            {
                assert(std::equal(plain[start].begin(), plain[start].end(), distances(topology, start).begin()));
            }
        }
    }
}
}

int main()
{
    check_exceptions();
    check_transfer_relaxations();
    check_weight_limits();
    check_shared_endpoints();
    check_interleaved_additions();
    compare_directed_graphs();
}
