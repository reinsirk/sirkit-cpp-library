// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Steiner_Tree_Extension.cpp"

#include <array>
#include <cassert>
#include <utility>

int main()
{
    const std::array<sirkit::SteinerTreeEdge, 4> edges{{{0, 1, 2}, {1, 2, 3}, {1, 3, 4}, {3, 4, 1}}};
    const std::array fixed{0, 2};
    const sirkit::SteinerTreeExtension extension(6, edges, fixed);
    assert(extension.size() == 6);
    assert(extension.cost(3) == 9);
    assert(!extension.cost(5));
    const auto costs = extension.costs();
    assert(costs[1] == 5 && costs[4] == 10);
    const std::array pairs{std::pair{3, 4}, std::pair{1, 2}, std::pair{4, 5}};
    const auto answers = extension.pair_costs(pairs);
    assert(answers[0] == 10 && answers[1] == 5 && !answers[2]);
}
