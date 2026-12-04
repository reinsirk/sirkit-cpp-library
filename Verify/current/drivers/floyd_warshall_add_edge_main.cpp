// SPDX-License-Identifier: CC0-1.0
#include "Verify/current/common/fast_io.hpp"

#include <cstdint>
#include <vector>

int main()
{
    using namespace sirkit;
    int n{}, m{}, q{};
    verify_in >> n >> m >> q;
    struct Road { int from, to; std::int64_t weight; };
    std::vector<Road> roads(m);
    for (auto &[from, to, weight] : roads)
    {
        verify_in >> from >> to >> weight;
        --from;
        --to;
    }

    struct Query { int first, second; };
    std::vector<Query> queries(q);
    std::vector<bool> closed(m);
    for (auto &[first, second] : queries)
    {
        int type;
        verify_in >> type >> first;
        --first;
        if (type == 1)
        {
            closed[first] = true;
            second = -1;
        }
        else
        {
            verify_in >> second;
            --second;
        }
    }

    std::vector distances(n, std::vector<std::int64_t>(n, kInf));
    for (int id = 0; id < m; ++id)
        if (!closed[id])
        {
            const auto [u, v, w] = roads[id];
            distances[u][v] = distances[v][u] = w;
        }
    FloydWarshall(distances);
    std::vector<std::int64_t> answers;
    for (auto it = queries.rbegin(); it != queries.rend(); ++it)
    {
        const auto [first, second] = *it;
        if (second == -1)
        {
            const auto [u, v, w] = roads[first];
            FloydWarshallAddEdge(distances, u, v, w);
            FloydWarshallAddEdge(distances, v, u, w);
        }
        else
        {
            const auto result = distances[first][second];
            answers.push_back(result == kInf ? -1 : result);
        }
    }
    for (auto it = answers.rbegin(); it != answers.rend(); ++it)
        verify_out << *it << '\n';
}
