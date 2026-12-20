# 最小直径全域木

無向グラフの全頂点を結ぶ木のうち、最も遠い2頂点間の距離が最小になるものを1つ返します。距離は木の上で通る辺の重みの和です。たとえば、どの2拠点の間でも移動時間がなるべく長くならないように、拠点を木で結ぶときに使えます。

```cpp
using Edge = sirkit::MinimumDiameterTreeEdge;
const std::array edges{Edge{0, 1, 1}, Edge{1, 2, 2}, Edge{0, 2, 9}};
const auto tree = sirkit::minimum_diameter_spanning_tree(3, edges);
if (tree) {
    // tree->diameter == 3。辺番号 0 と 1 を使い、0 から 2 へ 1 を経由する。
    std::vector<Edge> selected;
    for (const auto id : tree->edge_ids) {
        selected.push_back(edges[id]);
    }
}
```

## `minimum_diameter_spanning_tree`

```text
std::optional<MinimumDiameterTreeResult> minimum_diameter_spanning_tree(
    int n, std::span<const MinimumDiameterTreeEdge> edges);
```

- `n` は頂点数です。頂点番号は `0` 以上 `n` 未満です。
- `edges` の各要素は `{from, to, weight}` です。端点は `int`、重みは非負の `std::int64_t` で、0 も使えます。自己辺は無視します。多重辺では最も軽い辺を使い、同じ重みなら入力で先の辺を残します。
- 戻り値の `diameter` は最小直径、`edge_ids` は選んだ $n-1$ 辺の **元の入力における0始まりの添字** です。出力順や、複数の最適な木のうちどれを返すかは保証しません。

空グラフまたは非連結グラフなら `std::nullopt`、1頂点なら直径0で辺を含まない木を返します。最適直径が `std::int64_t` の上限を超えると `std::overflow_error` を送出します。使わない経路だけが上限を超えても構いません。

頂点数が負、または $n^2$ 個の64ビット距離を添字で扱えない場合は `std::length_error` です。実行時検査を有効にしているとき、範囲外の端点は `std::out_of_range`、負の重みは `std::invalid_argument` です。

## 計算量

入力を $n$ 頂点 $m$ 辺とします。自己辺と多重辺を整理してから、葉を繰り返し取り除いて残る部分を $k$ 頂点 $r$ 辺とします。固定64ビットの整数で計算すると、時間は $O(n+m+k(k+r))$、領域は $O(n+m+k^2)$ です。木や、閉路が1つの連結グラフでは時間・領域ともに $O(n+m)$ です。

[使用例](../Examples/minimum_diameter_spanning_tree_example.cpp) ／ [Verify](../Verify/current/submissions/minimum_diameter_spanning_tree.cpp) ／ [Hassin・Tamir (1995)](https://doi.org/10.1016/0020-0190(94)00183-Y)

[アルゴリズム解説](algorithms/minimum_diameter_spanning_tree.md)
