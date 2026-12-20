// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Cycle_Detection.cpp"
#include <cassert>
#include <cstdint>
#include <numeric>
#include <random>
#include <set>
#include <utility>
#include <vector>

int main()
{
    try
    {
        sirkit::detail::cycle_arc_count(4, 2, 7);
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
    // 小さい添字型で、末尾と番兵が収まる最後の辺数と、その直後を再現する。
    for (bool directed : {false, true})
    {
        const int limit = directed ? 255 : 127;
        for (int n : {limit, limit + 1})
        {
            std::vector<std::pair<int, int>> ring;
            for (int v = 0; v < n; ++v) ring.emplace_back(v, (v + 1) % n);
            const auto check = [&](const auto &result)
            {
                assert(result && result->vertices.size() == ring.size());
                assert(result->edge_ids.size() == ring.size());
                for (int i = 0; i < n; ++i)
                {
                    const int v = directed ? i : (n - i) % n;
                    assert(result->vertices[i] == v);
                    assert(result->edge_ids[i] == static_cast<std::size_t>(directed ? i : n - 1 - i));
                }
            };
            check(sirkit::detail::find_cycle_dispatch<std::uint8_t>(n, ring, directed));
            check(sirkit::find_cycle(n, ring, directed));
        }
    }
    std::mt19937 random(4816);
    for (int n = 0; n <= 12; ++n)
    {
        for (int trial = 0; trial < 80; ++trial)
        {
            std::vector<std::pair<int, int>> edges;
            const auto m = random() % 25;
            for (unsigned i = 0; n != 0 && i < m; ++i)
            {
                edges.emplace_back(random() % n, random() % n);
            }
            for (bool directed : {false, true})
            {
                bool expected = false;
                if (directed)
                {
                    std::vector<std::vector<bool>> reachable(n, std::vector<bool>(n));
                    for (auto [u, v] : edges)
                    {
                        reachable[u][v] = true;
                    }
                    for (int k = 0; k < n; ++k)
                    {
                        for (int i = 0; i < n; ++i)
                        {
                            for (int j = 0; j < n; ++j)
                            {
                                reachable[i][j] = reachable[i][j] || (reachable[i][k] && reachable[k][j]);
                            }
                        }
                    }
                    for (int v = 0; v < n; ++v)
                    {
                        expected = expected || reachable[v][v];
                    }
                }
                else
                {
                    std::vector<int> component(n);
                    std::iota(component.begin(), component.end(), 0);
                    for (auto [u, v] : edges)
                    {
                        if (component[u] == component[v])
                        {
                            expected = true;
                        }
                        const int old = component[v], replacement = component[u];
                        for (int &label : component)
                        {
                            if (label == old)
                            {
                                label = replacement;
                            }
                        }
                    }
                }
                const auto result = sirkit::find_cycle(n, edges, directed);
                assert(bool(result) == expected);
                if (!result)
                {
                    continue;
                }
                const auto &ids = result->edge_ids;
                const auto &vertices = result->vertices;
                assert(!ids.empty() && ids.size() == vertices.size());
                assert(std::set<std::size_t>(ids.begin(), ids.end()).size() == ids.size());
                assert(std::set<int>(vertices.begin(), vertices.end()).size() == vertices.size());
                for (std::size_t i = 0; i < ids.size(); ++i)
                {
                    assert(ids[i] < edges.size());
                    const auto [from, to] = edges[ids[i]];
                    const auto u = vertices[i], v = vertices[(i + 1) % ids.size()];
                    assert((from == u && to == v) || (!directed && from == v && to == u));
                }
            }
        }
    }
    const std::vector<std::pair<int, int>> parallel{{0, 1}, {0, 1}};
    assert(sirkit::find_cycle(2, parallel, false)->edge_ids.size() == 2);
    assert(!sirkit::find_cycle(2, parallel));
    try
    {
        sirkit::find_cycle(-1, {});
        assert(false);
    }
    catch (const std::length_error &)
    {
    }
#ifndef SKIP_RUNTIME_CHECKS
    for (const auto &bad : {std::pair{-1, 0}, {2, 0}, {0, -1}, {0, 2}})
    {
        try
        {
            sirkit::find_cycle(2, {&bad, 1});
            assert(false);
        }
        catch (const std::out_of_range &)
        {
        }
    }
    try
    {
        sirkit::find_cycle(1, parallel);
        assert(false);
    }
    catch (const std::out_of_range &)
    {
    }
#endif
}
