# 頂点重みを更新できる木の距離和

木の頂点ごとに重みを持たせて、指定した頂点までの距離と各重みの積を合計します。経路を指定すると、その上の全頂点についての合計も求められます。辺の長さは固定で、頂点の重みは後から変更できます。

```cpp
using Edge = sirkit::TreeDistanceSumEdge<std::int64_t>;
const std::vector<Edge> edges{{0, 1, 2}, {1, 2, 3}};
const std::vector<std::int64_t> weights{4, 0, 1};
sirkit::TreeDistanceSums tree(3, edges, weights);
auto a = tree.sum_at(1);        // 4×2 + 1×3 = 11
tree.add(1, 2);
auto b = tree.sum_path(0, 2);   // 9 + 11 + 26 = 46
```

## 木と初期値を渡す

```text
TreeDistanceSums<T>(n, edges, weights = {}, root = 0)
```

- 頂点番号は 0 始まりです。`edges` には無向木の各辺を `TreeDistanceSumEdge<T>{from, to, length}` で 1 回ずつ並べます。`length` の既定値は 1 です。
- `weights` は頂点番号順の初期値です。省略するか空の列を渡すと、全頂点の重みを 0 にします。
- `root` は前処理で使う根です。どの頂点を根に選んでも答えは同じです。空木なら根を 0、辺と初期値を空にします。空木には更新・照会できません。

`T` の既定値は `std::uint64_t` です。例のように辺の `std::vector` を渡すと、辺の型から `T` を推論できます。加減乗算と整数からの変換ができる環の型を使ってください。組み込み整数は `bool` を除く 64 ビット以下の型に対応し、その型のビット幅で計算が周回します。剰余型を使えば、その法での結果を得られます。

## 更新と照会

`d(u,v)` は頂点 `u` と `v` を結ぶ単純パス上の辺長の和です。負の長さも使えます。

| 操作 | 内容 |
| --- | --- |
| `add(v, delta)` | 頂点 `v` の重みに `delta` を加える。 |
| `sum_at(v)` | 全頂点 $r$ について $W[r] \cdot d(r,v)$ を合計し、`T` で返す。 |
| `sum_path(u, v)` | `u` から `v` までの各頂点 `x` に対する `sum_at(x)` の合計を `T` で返す。両端も含み、`u == v` なら 1 頂点分。 |

`T` の各演算とコピーが定数時間なら、構築に $O(1+n)$ 時間・領域を使い、更新と照会はそれぞれ最悪 $O(\log(n+1))$ 時間です。

[使用例](../Examples/tree_distance_sums_example.cpp) · [Verify問題](https://atcoder.jp/contests/scpc2026-div1/tasks/scpc2026_div1_l)

[アルゴリズム解説](algorithms/tree_distance_sums.md)
