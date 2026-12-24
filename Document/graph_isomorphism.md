# グラフの同型判定と対応の復元

頂点番号を付け替えて、2つのグラフの辺をすべて一致させられるか調べます。対応が必要なら `graph_isomorphism`、判定だけなら `graphs_isomorphic` を使います。すでに置換があるときは `is_graph_isomorphism` で照合できます。

```cpp
using Edges = std::vector<std::pair<int, int>>;
const Edges a{{0, 1}, {1, 2}}, b{{2, 0}, {0, 1}};
auto p = sirkit::graph_isomorphism(3, a, b, true);
if (p) {
    int start = (*p)[0];  // 2。a の始点 0 は b の始点 2 へ移る
    bool ok = sirkit::is_graph_isomorphism(*p, a, b, true);  // true
}
```

**探索は最悪で階乗時間です。** 特に、次数や近くの頂点の特徴がどれも似ているグラフでは、対応を何度も試す場合があります。無着色の無向木同士で判定だけが必要なら、線形時間の [`unrooted_trees_equal`](unrooted_tree_isomorphism.md) を使えます。

## グラフの渡し方

- 頂点は両方とも `0` から `n-1` です。辺に現れない孤立頂点も `n` に含めます。
- `first` と `second` にはそれぞれ辺 `{u, v}` の列を渡します。既定は無向で、1本につき1回だけ書きます。`directed=true` なら両方とも `u` から `v` への有向辺です。
- 自己ループと多重辺を許します。同じ辺が3回あれば、対応先にも3本必要です。辺を並べる順序は問いません。
- `first_colors` と `second_colors` は各頂点に付けた整数の列です。長さ `n` で、同じ値の頂点同士だけを対応させます。空の列はそのグラフの全頂点が色0であることを表します。

例えば、次の星形のグラフでは、辺の向きを無視すると形が一致します。同じ位置に色7を指定すると、一方は端、他方は中央なので対応しません。

```cpp
std::vector<std::pair<int, int>> path{{0, 1}, {1, 2}}, fork{{0, 1}, {0, 2}};
std::vector<int> colors{7, 0, 0};
bool same = sirkit::graphs_isomorphic(3, path, fork);                       // true
bool arcs = sirkit::graphs_isomorphic(3, path, fork, true);                 // false
bool marked = sirkit::graphs_isomorphic(3, path, fork, false, colors, colors); // false
```

## 頂点の対応を1つ得る

```text
std::optional<std::vector<int>> graph_isomorphism(
    int n, std::span<const std::pair<int, int>> first,
    std::span<const std::pair<int, int>> second, bool directed = false,
    std::span<const int> first_colors = {}, std::span<const int> second_colors = {});
```

`first` の頂点 `i` に対応する `second` の頂点が `(*p)[i]` です。同型でなければ `std::nullopt` を返します。0頂点同士なら、空の置換を含む値を返します。対応が複数あるとき、どれを返すかは規定しません。

## 同型かどうかだけを調べる

```text
bool graphs_isomorphic(
    int n, std::span<const std::pair<int, int>> first,
    std::span<const std::pair<int, int>> second, bool directed = false,
    std::span<const int> first_colors = {}, std::span<const int> second_colors = {});
```

`graph_isomorphism` で対応が見つかるときに `true` を返します。両関数とも、2グラフの辺数の和を $m$、各成分の組について調べた探索木の節点数の合計を $S$ として $O((S+1)(n+m+1)\log(n+2))$ 時間、$O(n+m+1)$ 領域です。

## 手元の置換を照合する

```text
bool is_graph_isomorphism(
    std::span<const int> mapping, std::span<const std::pair<int, int>> first,
    std::span<const std::pair<int, int>> second, bool directed = false,
    std::span<const int> first_colors = {}, std::span<const int> second_colors = {});
```

`mapping.size()` を頂点数とし、`first` の頂点 `i` を `mapping[i]` へ写します。値が範囲外、同じ頂点を2回使う、頂点の色が違う、辺の向きや本数が合わない場合に `false` を返します。時間・領域ともに $O(n+m+1)$ です。

## 入力の上限と例外

頂点数は `INT_MAX / 2` 以下、各グラフの辺数は `INT_MAX / 4` 以下です。上限を超えると `std::length_error`、負の `n` には `std::invalid_argument` を送出します。通常版では、空でない色列の長さが違うと `std::invalid_argument`、辺の端点が範囲外なら `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、色列の長さと辺の端点の検査を省きます。

[使用例](../Examples/graph_isomorphism_example.cpp) ／ [ABC232 C の検証コード](../Verify/current/submissions/graph_isomorphism_abc232_c.cpp) ／ [全置換との比較](../Verify/current/tests/graph_isomorphism_reference_test.cpp)

[アルゴリズム解説](algorithms/graph_isomorphism.md)
