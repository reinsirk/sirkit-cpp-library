// SPDX-License-Identifier: CC0-1.0
#include "../DataStructure/Partially_Persistent_Union_Find.cpp"
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

int main()
{
    // 辺を追加した順番は1始まり。2本目は同じ成分の中にあるので版を増やさない。
    const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 0}, {2, 3}, {1, 2}, {4, 5}};
    sirkit::PartiallyPersistentUnionFind uf(6);
    std::vector<int> edge_number{0};
    int i = 0;
    for (auto [a, b] : edges)
    {
        ++i;
        if (uf.unite(a, b))
        {
            edge_number.push_back(i);
        }
    }

    // 0と3から合計4頂点に届くのは3本目、0と3が連結になるのは4本目。
    auto reached = uf.first_union_size_at_least(0, 3, 4);
    auto connected = uf.first_connected(0, 3);
    if (reached && connected)
    {
        std::cout << edge_number[*reached] << ' ' << edge_number[*connected] << '\n';
    }
    assert(uf.size(0, 2) == 2 && uf.union_size(0, 3, 2) == 4);
    assert(uf.size(0, 3) == 4 && uf.union_size(0, 3, 3) == 4);
    assert(uf.first_size_at_least(0, 3) == 3);
    assert(!uf.first_connected(0, 4) && uf.singleton_count() == 0);

    // 過去の成分サイズが不要な場合。成分に含まれる重みの合計も一緒に更新する。
    sirkit::PartiallyPersistentConnectivity light(3);
    std::vector<int> sum{5, 7, 11};
    light.unite(1, 0,
                [&](int keep, int lose)
                {
                    sum[keep] += sum[lose];
                });
    std::cout << sum[light.root(0)] << '\n';
    assert(!light.same(1, 0, 0) && light.same(1, 0, 1));
}
