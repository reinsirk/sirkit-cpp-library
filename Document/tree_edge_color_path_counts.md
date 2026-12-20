# 木のパスに現れる辺色を数える

木の異なる2頂点を結ぶパスについて、辺の色がちょうど1種類と、ちょうど2種類の場合を数えます。同じ色の辺を何本通っても、その色は1種類です。

## tree_edge_color_path_counts

```text
TreeEdgeColorPathCounts tree_edge_color_path_counts(
    int n, std::span<const TreeColorEdge> edges);
```

`TreeColorEdge{from, to, color}` で無向辺を1本ずつ渡します。端点は0始まり、色は任意の `std::int64_t` です。空の木には空の辺列を渡します。負の頂点数か辺数が木と一致しない入力は `std::length_error` です。 検査有効時は、端点が範囲外なら `std::out_of_range`、閉路や非連結があれば `std::invalid_argument` を送出します。

戻り値の `one_color` と `two_colors` はそれぞれの頂点対の件数で、型は `std::uint64_t` です。両端を入れ替えた対は同じ1組として数えます。頂点数が0または1なら両方0です。時間・領域はともに $O(n+1)$ です。

## 使用例

```cpp
const std::array edges{
    sirkit::TreeColorEdge{0, 1, 7},
    sirkit::TreeColorEdge{1, 2, 7},
    sirkit::TreeColorEdge{1, 3, 9},
};
const auto counts = sirkit::tree_edge_color_path_counts(4, edges);
assert(counts.one_color == 4 && counts.two_colors == 2);
```

3本の1辺パスと、色7を2回通る `0–1–2` が1色です。2色になるのは頂点3と頂点0または2を結ぶパスです。

[使用例](../Examples/tree_edge_color_path_counts_example.cpp)・[Verify](../Verify/current/submissions/tree_edge_color_path_counts.cpp)

[アルゴリズム解説](algorithms/tree_edge_color_path_counts.md)
