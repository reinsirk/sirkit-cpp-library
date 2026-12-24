# 区間に辺を張るグラフ

[Range_Edge_Graph.cpp](../Graph/Range_Edge_Graph.cpp) を使うと、出発区間の各頂点から到着区間の全頂点へ有向辺をまとめて張れます。元の頂点間の最短距離は全組の辺を1本ずつ張った場合と同じです。

## `RangeEdgeGraph`

```text
explicit RangeEdgeGraph(int n);
```

元の頂点に $0$ から $n-1$ までの番号を付け、出発費用と到着費用がどちらも $0$ の層を作ります。この層の番号は $0$ です。構築には $O(n+1)$ の時間と領域を使います。

$n$ が負のときや、構築・追加で補助頂点を含む頂点数が `int` の上限を超えるときは `std::length_error` を送出します。追加中に例外が起きた場合、追加前の層、頂点、辺は変わりません。

## `add_layer`

```text
std::size_t add_layer(std::span<const std::int64_t> departure,
                      std::span<const std::int64_t> arrival);
```

各頂点の出発費用と到着費用をそれぞれ $n$ 個渡すと、新しい層の番号を返します。呼び出した後は入力の配列を変更、破棄できます。追加時間は償却 $O(n+1)$、層ごとの領域は $O(n+1)$ です。

配列の長さが $n$ と異なると `std::invalid_argument` を送出します。どちらかの配列で最大値と最小値の差が `std::int64_t` の上限を超えると `std::overflow_error` を送出します。

## `add_range_edge`

```text
void add_range_edge(int l, int r, int left, int right, std::int64_t w,
                    std::size_t layer = 0);
```

半開区間 `[l,r)` の各頂点 `u` から `[left,right)` の各頂点 `v` へ、重み `w + departure[u] + arrival[v]` の有向辺を張ります。出発費用と到着費用には `layer` で指定した層を使います。層を省略すると重みは一律 `w` です。

両区間は $0 \le l \le r \le n$、$0 \le \mathrm{left} \le \mathrm{right} \le n$ を満たすように指定します。区間か層番号が不正なら `std::out_of_range` を送出します。どちらかが空区間なら何も追加しません。

追加する全組の重みの最小値が `std::int64_t` に収まらないときは `std::overflow_error` を送出します。ダイクストラ法を使うには、この最小値と通常の辺の重みを非負にします。個々の組の重みや経路上の和が `std::int64_t` の上限を超える場合もあるので、距離の型に注意してください。

補助頂点の追加は高々2個、辺の追加は $O(1+\log(n+1))$ 本です。追加時間は償却 $O(1+\log(n+1))$ で、同じ層の同じ区間対を続けて指定すると、2回目からは償却 $O(1)$ です。

## `add_edge`

```text
void add_edge(int u, int v, std::int64_t w);
```

元の頂点 `u` から `v` へ重み `w` の辺を1本張ります。層の費用は加えません。頂点番号が範囲外なら `std::out_of_range` を送出します。追加時間は償却 $O(1)$ です。

`SKIP_RUNTIME_CHECKS` を定義すると、配列の長さ、区間、頂点番号、層番号の検査を省きます。これらの条件を満たす入力を渡してください。

## `size`

```text
int size() const noexcept;
```

元の頂点数を $O(1)$ で返します。

## `vertex_count`

```text
int vertex_count() const noexcept;
```

補助頂点を含む頂点数を $O(1)$ で返します。

## `edges`

```text
const std::vector<RangeEdgeGraph::WeightedEdge> &edges() const noexcept;
```

拡張したグラフの辺列への参照を $O(1)$ で返します。`RangeEdgeGraph::WeightedEdge` は始点、終点、重みを順に持つ `std::tuple<int, int, std::int64_t>` です。層や辺の追加で、個々の辺への参照やイテレータが無効になることがあります。

## `graph`

```text
WGraph graph() const;
```

拡張したグラフの隣接リストを返します。`WGraph` は `std::vector<std::vector<Edge>>` で、`Edge` の `to` が終点、`w` が重みです。返した後の追加操作はこのリストに反映されません。拡張後の頂点数 $V$、辺数 $E$ に対し $O(V+E)$ の時間と領域を使います。

## 使用例

```cpp
sirkit::RangeEdgeGraph graph(5);
const std::array<std::int64_t, 5> departure{3, 1, 0, 0, 0};
const std::array<std::int64_t, 5> arrival{0, 0, 2, 6, 4};
const auto layer = graph.add_layer(departure, arrival);
graph.add_range_edge(0, 2, 2, 5, 10, layer);
graph.add_range_edge(0, 2, 3, 5, 5, layer);
graph.add_edge(3, 1, 2);
const auto adjacent = graph.graph();
```

頂点0から3へは2本の辺があり、重みは $10+3+6=19$ と $5+3+6=14$ です。安い方を通って頂点1へ進むと、合計は $14+2=16$ になります。

[最短距離を求める使用例](../Examples/range_edge_graph_example.cpp) では拡張後の辺列を [Dijkstra](dijkstra.md) に渡します。この関数が扱える辺の重みは $0$ 以上 $10^9$ 以下です。

[乗車区間と降車区間のVerify](../Verify/current/submissions/range_edge_graph_express.cpp)・[アルゴリズム解説](algorithms/range_edge_graph.md)
