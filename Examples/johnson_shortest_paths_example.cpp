#include "../Graph/Johnson_Shortest_Paths.cpp"

#include <cassert>
#include <vector>

int main()
{
    const std::vector<sirkit::JohnsonEdge> edges{{0, 1, -3}, {1, 2, 4}};
    const sirkit::JohnsonShortestPaths graph(3, edges);
    if (graph.size() != 3 || graph.has_negative_cycle())
    {
        return 1;
    }
    const auto from_zero = graph.distances(0);
    const auto from_one = graph.distances(1);
    assert(from_zero[2] == 1);
    assert(!from_one[0] && from_one[2] == 4);

    int rows = 0;
    auto consume = [&](int source, [[maybe_unused]] auto row)
    {
        if (source == 0)
        {
            assert(row[2] == 1);
        }
        ++rows;
    };
    const bool ok = sirkit::for_each_johnson_distance_row(3, edges, consume);
    return ok && rows == 3 ? 0 : 1;
}
