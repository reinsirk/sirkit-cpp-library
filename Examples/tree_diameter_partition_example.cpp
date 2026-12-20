#include "../Graph/Tree_Diameter_Partition.cpp"

#include <cassert>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 3}, {3, 4}};
    const auto result = sirkit::minimum_tree_diameter_partition(5, edges, 2);
    assert(result.components == 2);
    assert(result.cut_edges.size() == 1);
}
