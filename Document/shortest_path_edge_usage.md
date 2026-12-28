# 最短路で使う辺

[Shortest_Path_Edge_Usage.cpp](../Graph/Shortest_Path_Edge_Usage.cpp) は、始点から終点までの最短距離を求め、各辺を通る最短路があるか、すべての最短路がその辺を通るかを調べます。

## `shortest_path_edge_usage`

```text
sirkit::ShortestPathEdgeUsage sirkit::shortest_path_edge_usage(
    int n, std::span<const sirkit::ShortestPathEdge> edges,
    int source, int target, bool undirected = false);
```

頂点数 `n`、辺の列 `edges`、始点 `source`、終点 `target` を渡します。辺 `sirkit::ShortestPathEdge{from, to, weight}` は頂点 `from` から `to` に向かう長さ `weight` の有向辺です。無向グラフなら `undirected = true` とし、各辺を一度だけ渡します。

戻り値 `sirkit::ShortestPathEdgeUsage` の `distance` は最短距離を格納した `std::optional<std::uint64_t>` です。`edge_use` は長さ `edges.size()` の `std::vector<sirkit::ShortestPathEdgeUse>` で、`edge_use[i]` が入力の辺 `i` の判定です。

- `none` の辺を通る最短路はありません。
- `some` の辺は一部の最短路が通ります。
- `all` の辺はすべての最短路が通ります。この辺を取り除くと最短距離が増えるか、終点に到達できなくなります。

到達不能な場合と、最短距離が `std::uint64_t` の最大値を超える場合は、`distance` が `std::nullopt` になります。最大値ちょうどの距離は返せます。始点と終点が同じなら最短距離は0です。`distance` が `std::nullopt` または0なら、すべての辺を `none` と判定します。

### 制約と計算量

- `n` は1以上で、頂点番号は0以上 `n` 未満です。始点、終点、各辺の端点が範囲外なら `std::out_of_range` を送出します。
- 辺の長さは正の `std::uint64_t` です。長さが0なら `std::invalid_argument` を送出します。
- `SKIP_RUNTIME_CHECKS` を定義すると、頂点番号と辺の長さの検査を省略します。
- 平行辺は入力順に区別します。自己ループも渡せますが、長さが正なので常に `none` です。

辺数を $m$ とすると、時間は $O((n+m)\log(n+m+1))$、領域は $O(n+m)$ です。

## 使用例

```cpp
using Edge = sirkit::ShortestPathEdge;
const std::array edges{Edge{0, 1, 2}, Edge{1, 2, 3}, Edge{2, 3, 1},
                       Edge{0, 2, 5}, Edge{1, 3, 7}};
const auto routes = sirkit::shortest_path_edge_usage(4, edges, 0, 3);
// routes.distance は 6
// routes.edge_use は入力順に some, some, all, some, none
```

`std::array` には `<array>` を使います。最短路は $0\to1\to2\to3$ と $0\to2\to3$ の2本です。どちらも通るのは $2\to3$ の辺だけです。

[使用例](../Examples/shortest_path_edge_usage_example.cpp) ／ [Verify](../Verify/current/submissions/shortest_path_edge_usage.cpp)

[アルゴリズム解説](algorithms/shortest_path_edge_usage.md)
