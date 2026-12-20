# 支配木

有向グラフで `root` から `v` へ向かうすべての経路が `u` を通るとき、`u` は `v` を支配します。`dominator_tree` は、各頂点を支配する自身以外の頂点のうち、木で最も近い頂点を求めます。

```cpp
const std::vector<std::vector<int>> graph{{1, 2}, {3}, {3}, {4}, {}, {}};
const auto parent = sirkit::dominator_tree(graph, 0); // {0, 0, 0, 0, 3, -1}
```

## `dominator_tree`

```text
std::vector<int> dominator_tree(const std::vector<std::vector<int>> &graph, int root);
```

`graph[v]` に頂点 `v` の出辺の行き先を入れます。頂点番号は0始まりです。`root` 自身には `root`、到達不能な頂点には `-1` を返します。自己ループと多重辺も扱えます。

例の頂点3には、0から1を通る経路と2を通る経路があります。どちらも通るのは端点だけなので、3の直近支配頂点は0です。頂点4に向かうには必ず3を通るため、4の直近支配頂点は3です。

検査有効時は、始点と始点から到達できる頂点の出辺を検査します。範囲外の頂点番号があれば `std::out_of_range` を送出します。到達できない頂点の出辺は調べません。

頂点数を `N`、辺数を `M` として、時間は `O((N+M) log(N+1))`、領域は `O(N+M)` です。

[使用例](../Examples/dominator_tree_example.cpp) ／ [Verify](../Verify/current/submissions/dominator_tree.cpp)

参考 [Luzhiled](https://ei1333.github.io/library/graph/others/dominator-tree.hpp)

[アルゴリズム解説](algorithms/dominator_tree.md)
