# 最小全域木・最小全域森

無向グラフの各連結成分を、重みの合計が最小になるようにつなぎます。無向辺は `SpanningTreeEdge{from, to, weight}` で作ります。

```cpp
const std::vector<sirkit::SpanningTreeEdge> edges{{0, 1, 4}, {1, 2, 1}, {0, 2, 2}};
const auto ids = sirkit::minimum_spanning_forest(3, edges); // {1, 2}
```

## `minimum_spanning_forest`

```text
std::vector<std::size_t> minimum_spanning_forest(int n, std::span<const SpanningTreeEdge> edges);
```

選んだ辺の番号を返します。頂点と辺の番号は0始まりです。出力は重みの昇順で、同じ重みでは入力順です。負の重み・多重辺・自己ループを許します。孤立頂点からは辺を選びません。

頂点数を `N`、辺数を `M` として、最悪時間は `O(N+M log(M+1))`、領域は `O(N+M)` です。辺数が1,024以上なら、辺を基数ソートで整列します。重み差と辺番号が合わせて64ビットに収まる場合は、両方を1つの整数に詰めて作業領域を抑えます。重みの幅が広い場合は両方を個別に保持し、重み差だけで安定ソートします。

[使用例](../Examples/minimum_spanning_tree_example.cpp) ／ [Verify](../Verify/current/submissions/minimum_spanning_tree.cpp)

[アルゴリズム解説](algorithms/minimum_spanning_tree.md)
