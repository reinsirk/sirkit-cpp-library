// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Tree_Path_Coverage.cpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

int main()
{
    using Edge = sirkit::TreePathCoverageEdge;
    const std::array edges{Edge{0, 1, 5}, Edge{1, 2, 4}, Edge{1, 3, 3}, Edge{0, 4, 6}};

    // 2と3を選ぶと辺(0,1)を共有する。2と4なら重みを全て足せる。
    const auto [scores, order] = sirkit::maximum_tree_path_coverage(5, edges);
    assert((scores == std::vector<std::int64_t>{0, 9, 15, 18, 18, 18}));
    assert(order[0] == 2 && order[1] == 4);

    // 選んだ頂点に応じて加点または減点する。3を先に、次に2を選ぶと10+4点。
    const std::array<std::int64_t, 5> rewards{0, -1, 0, 2, -9};
    const auto result = sirkit::maximum_tree_path_coverage(5, edges, 0, rewards);
    assert(result.order[0] == 3 && result.order[1] == 2);
    assert((result.scores == std::vector<std::int64_t>{0, 10, 14, 14, 13, 10}));
}
