# 直径の上限を守る木の最小分割

木から辺を取り除き、残る各成分の直径を `r` 以下にします。できる木の最小個数と、実際に取り除く辺を返します。最初から複数の木があっても使えます。

## minimum_tree_diameter_partition

```cpp
TreeDiameterPartition minimum_tree_diameter_partition(
    int n, std::span<const std::pair<int, int>> edges, int r);
```

- `n` は頂点数です。頂点番号は 0 から n−1 までです。
- `edges` には無向辺の両端を1辺につき1組ずつ渡します。辺の重みはすべて1です。
- `r` は同じ成分内で許す2頂点間の距離の上限です。距離はパスの辺数で数えます。孤立点の直径は0です。

戻り値の `components` は分割後の成分数です。切断回数は `cut_edges.size()` で、元が空でない木なら `components - 1` に等しくなります。`cut_edges` には切る辺の **入力順の0始まりの添字** が入ります。最適解が複数ある場合はそのうち1つを返します。出力順は未規定です。

## 使用例

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {1, 2}, {2, 3}, {3, 4}};
auto result = sirkit::minimum_tree_diameter_partition(5, edges, 2);
assert(result.components == 2);
assert(result.cut_edges.size() == 1);
auto [u, v] = edges[result.cut_edges.front()];
```

5頂点のパスの直径は4です。中央付近で1辺を切って、2頂点と3頂点の木に分けると、直径はそれぞれ1と2になります。

## 境界と計算量

空の森は0成分です。`r = 0` では全辺を切ります。検査有効時は負の頂点数や上限、閉路（自己辺や多重辺を含む）で `std::invalid_argument`、端点の範囲外で `std::out_of_range` を送出します。時間と領域はともに O(n+1) です。再帰は使いません。

[実行例](../Examples/tree_diameter_partition_example.cpp) · [Verify（ARC116 E）](https://atcoder.jp/contests/arc116/tasks/arc116_e) · [アルゴリズム解説](algorithms/tree_diameter_partition.md)
