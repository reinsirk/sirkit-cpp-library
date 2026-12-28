// SPDX-License-Identifier: CC0-1.0
#include "../Graph/Near_Tree_Simple_Paths.cpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

int main()
{
    using Edge = std::pair<int, int>;
    const std::array edges{Edge{0, 1}, Edge{1, 2}, Edge{2, 4}, Edge{0, 3}, Edge{3, 4}, Edge{4, 5}};
    const auto counts = sirkit::near_tree_simple_path_counts(6, edges, 0, 5);
    assert((counts == std::vector<std::uint64_t>{0, 0, 0, 1, 1, 0}));

    // 辺の費用が違うときは、区間ごとに元の辺番号を引ける。
    const std::array cost{4, 1, 2, 2, 8, 5};
    std::vector<int> totals(6);
    const auto add_cost = [&](int length, auto path)
    {
        for (const auto &part : path)
        {
            for (auto id : part.edge_ids)
            {
                totals[length] += cost[id];
            }
        }
    };
    sirkit::for_each_near_tree_simple_path(6, edges, 0, 5, add_cost);
    assert(totals[3] == 15 && totals[4] == 12);

    // 長さ4のパスを1本だけ、終点から逆向きにたどる。使う辺の番号をコピーして列挙を止める。
    std::vector<std::size_t> chosen;
    const auto save_one = [&](int length, std::span<const sirkit::NearTreePathSegment> path)
    {
        if (length != 4)
        {
            return true;
        }
        for (const auto &part : path)
        {
            chosen.insert(chosen.end(), part.edge_ids.begin(), part.edge_ids.end());
        }
        return false;
    };
    sirkit::for_each_near_tree_simple_path(6, edges, 5, 0, save_one);
    assert((chosen == std::vector<std::size_t>{5, 2, 1, 0}));
}
