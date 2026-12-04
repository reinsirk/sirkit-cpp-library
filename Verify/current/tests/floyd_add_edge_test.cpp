// SPDX-License-Identifier: CC0-1.0
#include "../../../Graph/Floyd-Warshall.cpp"

#include <algorithm>
#include <cassert>
#include <limits>
#include <random>

using Matrix = std::vector<std::vector<std::int64_t>>;
using namespace sirkit;

template <class Error, class Func>
void throws(Func f)
{
    try { f(); }
    catch (const Error &) { return; }
    assert(false);
}

void compare_with_rebuild()
{
    std::mt19937 rng(267);
    constexpr int n = 7;
    for (int trial = 0; trial < 120; ++trial)
    {
        Matrix edges(n, std::vector<std::int64_t>(n, kInf));
        Matrix distances = edges;
        std::vector<std::vector<int>> next;
        assert(!FloydWarshall(distances, next));
        auto distance_only = distances;
        for (int update = 0; update < 24; ++update)
        {
            int u = rng() % n, v = rng() % n;
            if (trial % 3 == 1 && u > v) std::swap(u, v);
            auto weight = static_cast<std::int64_t>(rng() % 13) - 4;
            if (trial % 3 == 0 || (u == v && trial % 3 == 1)) weight += 5;
            edges[u][v] = std::min(edges[u][v], weight);
            auto expected = edges;
            const auto cycle = FloydWarshall(expected);
            assert(FloydWarshallAddEdge(distances, next, u, v, weight) == cycle);
            assert(FloydWarshallAddEdge(distance_only, u, v, weight) == cycle);
            assert(distances == expected && distance_only == expected);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j)
                {
                    const auto path = FloydWarshallPath(next, i, j);
                    if (expected[i][j] == kInf || expected[i][j] == -kInf)
                    {
                        assert(path.empty());
                        continue;
                    }
                    assert(!path.empty() && path.front() == i && path.back() == j);
                    std::int64_t sum = 0;
                    for (std::size_t k = 1; k < path.size(); ++k)
                    {
                        const auto w = edges[path[k - 1]][path[k]];
                        assert(w != kInf);
                        sum += w;
                    }
                    assert(sum == expected[i][j]);
                }
        }
    }
}

int main()
{
    compare_with_rebuild();
    constexpr auto inf = std::numeric_limits<std::int64_t>::max();
    for (const auto weight : {inf - 1, -inf + 1})
    {
        Matrix d{{0, weight, inf}, {inf, 0, inf}, {inf, inf, 0}};
        auto out_of_range = d;
        throws<std::overflow_error>([&] { FloydWarshallAddEdge(out_of_range, 1, 2, weight, inf); });
        assert(!FloydWarshallAddEdge(d, 1, 2, -weight, inf));
        assert(d[0][2] == 0);
    }
    Matrix d{{0, 4}, {inf, 0}};
    throws<std::invalid_argument>([&] { FloydWarshallAddEdge(d, 0, 1, 2, 0); });
#ifndef SKIP_RUNTIME_CHECKS
    throws<std::out_of_range>([&] { FloydWarshallAddEdge(d, -1, 1, 0, inf); });
    throws<std::out_of_range>([&] { FloydWarshallAddEdge(d, 0, 2, 0, inf); });
    for (const auto weight : {inf, -inf})
        throws<std::out_of_range>([&] { FloydWarshallAddEdge(d, 0, 1, weight, inf); });
    Matrix malformed{{0, 1}, {}};
    throws<std::invalid_argument>([&] { FloydWarshallAddEdge(malformed, 0, 1, 0, inf); });
    std::vector<std::vector<int>> next{{0, 1}};
    throws<std::invalid_argument>([&] { FloydWarshallAddEdge(d, next, 0, 1, 0, inf); });
    next.emplace_back();
    throws<std::invalid_argument>([&] { FloydWarshallAddEdge(d, next, 0, 1, 0, inf); });
#endif
}
