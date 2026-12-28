// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Directed_Postman_Route.cpp"
#include <iostream>
#include <vector>

int main()
{
    const std::vector<sirkit::DirectedPostmanEdge> edges{{0, 1, 3}, {0, 1, 5}, {1, 0, 2}};
    if (const auto plan = sirkit::minimum_directed_postman_plan(2, edges))
    {
        std::cout << plan->cost << ' ' << plan->finish << '\n'; // 10 1
        std::cout << plan->traversals[2] << '\n';               // 1
    }
    if (const auto route = sirkit::minimum_directed_postman_route(2, edges, 0, 0))
    {
        std::cout << route->cost << '\n'; // 12
        for (int v : route->vertices)
        {
            std::cout << v << ' '; // 0 1 0 1 0
        }
        std::cout << '\n';
    }
}
