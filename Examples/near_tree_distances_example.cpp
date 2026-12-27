// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Near_Tree_Distances.cpp"

#include <array>
#include <cassert>
#include <utility>

int main()
{
    using Edge = std::pair<int, int>;
    const std::array edges{Edge{0, 1}, Edge{1, 2}, Edge{2, 3}, Edge{3, 4}, Edge{4, 5}, Edge{1, 4}, Edge{3, 5}};
    const sirkit::NearTreeDistances distances(7, edges);

    assert(distances.size() == 7);
    assert(distances.distance(0, 5) == 3); // 0 → 1 → 4 → 5
    assert(distances.distance(2, 5) == 2); // 2 → 3 → 5
    assert(distances.distance(4, 4) == 0);
    assert(distances.distance(0, 6) == -1);
}
