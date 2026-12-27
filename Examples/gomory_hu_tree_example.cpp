// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Bottleneck_Pair_Histogram.cpp"
#include "../Graph/Gomory_Hu_Tree.cpp"
#include <iostream>
#include <vector>

int main()
{
    // 容量2の三角形、容量1の橋、孤立点4。
    const std::vector<sirkit::GomoryHuEdge> edges{{0, 1, 2}, {1, 2, 2}, {2, 0, 2}, {2, 3}};
    const sirkit::GomoryHuTree tree(5, edges);
    const auto cut = tree.min_cut(1, 3).value();
    std::cout << cut.value << '\n'; // 1
    for (const int v : tree.cut_side(cut.edge_id))
    {
        std::cout << v << '\n'; // 3
    }

    // 木のパスの最小重みごとに頂点対を数える。
    std::vector<sirkit::BottleneckEdge> links;
    for (const auto &[u, v, weight] : tree.edges())
    {
        links.push_back({u, v, weight});
    }
    for (const auto &bucket : sirkit::bottleneck_pair_histogram(tree.size(), links))
    {
        std::cout << bucket.weight << ' ' << bucket.maximin_pairs << '\n'; // 0 4、1 3、4 3
    }
}
