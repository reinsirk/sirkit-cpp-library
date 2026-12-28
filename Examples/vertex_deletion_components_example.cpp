// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Vertex_Deletion_Components.cpp"

#include <array>
#include <iostream>
#include <utility>

int main()
{
    const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
    const auto counts = sirkit::vertex_deletion_component_counts(4, edges);
    std::cout << counts.original_count << '\n';    // 2
    std::cout << counts.after_deleting[1] << '\n'; // 3

    // 分かれる頂点対も調べたいときは、この呼び出しで成分数も一緒に求まる。
    const auto report = sirkit::vertex_deletion_components(4, edges);
    std::cout << report.separated_pairs[1] << '\n'; // 1
}
