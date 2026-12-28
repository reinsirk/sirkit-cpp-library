# 木に近い無向グラフの単純パス

2 頂点を結ぶ単純パスを、長さ別に数えたり、1 本ずつ取り出したりできます。単純パスは同じ頂点を 2 度通りません。長さは通る辺の本数です。

- 頂点数を $n$、辺数を $m$ とします。`edges` は無向辺の両端の組を並べた列です。頂点番号と入力順の辺番号は 0 始まりです。
- 多重辺は辺番号で区別します。自己ループは使いません。始点 `source` と終点 `target` が同じなら長さ 0 のパスが 1 本、別の連結成分にあれば 0 本です。
- 始点の連結成分にある辺のうち、全域木に含まれない本数を $k$ とします。連結グラフなら $k=m-n+1$ です。計算時間は $k$ に対して指数的に増えるので、木に少数の辺を加えたグラフに向いています。

## `near_tree_simple_path_counts`

```text
std::vector<std::uint64_t> near_tree_simple_path_counts(
    int n, std::span<const std::pair<int, int>> edges,
    int source, int target);
```

戻り値は長さ $n$ の列です。添字 $i$ に始点から終点までの長さ $i$ の単純パスの個数を格納します。どれか 1 つの個数が `std::uint64_t` に収まらない場合は `std::overflow_error` を送出します。

時間は $O(n+m+(k+1)2^k)$、領域は $O(n+m)$ です。

## `for_each_near_tree_simple_path`

```text
template <class Visit>
void for_each_near_tree_simple_path(
    int n, std::span<const std::pair<int, int>> edges,
    int source, int target, Visit &&visit);
```

各パスについて `visit(int length, std::span<const NearTreePathSegment> path)` を呼びます。`length` は元のグラフでの辺数です。`path` には、途中に分岐のない区間を始点から順に並べます。区間の数は `length` と異なることがあります。

- `NearTreePathSegment` の `int from` と `int to` は区間の始点と終点です。`std::span<const std::size_t> edge_ids` は、その区間を `from` から `to` にたどる順に並べた元の辺番号です。
- `path` と `edge_ids` はその回の `visit` の実行中だけ有効です。区間をコピーしても、辺番号の列は複製されません。呼び出し後も必要なら辺番号自体をコピーします。
- `visit` の戻り値は `void` または `bool` です。`void` なら全て列挙し、`bool` なら `false` が返った時点で終了します。列挙順は未規定です。長さ 0 のパスでは `path` は空です。

時間は $O(n+m+(k+1)2^k)$ に `visit` の処理時間を加えたものです。作業領域は $O(n+m)$ です。

## 入力の検査

どちらの関数でも $n \ge 1$ が必要です。始点、終点、各辺の両端には $0$ 以上 $n$ 未満の頂点番号を渡します。通常版では範囲外の頂点番号に対して `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省けるのは頂点番号の検査だけです。個数の桁あふれは常に検出します。

## 使用例

```cpp
using Edge = std::pair<int, int>;
const std::array edges{Edge{0, 1}, Edge{1, 2}, Edge{2, 4}, Edge{0, 3}, Edge{3, 4}, Edge{4, 5}};
const auto counts = sirkit::near_tree_simple_path_counts(6, edges, 0, 5);
assert((counts == std::vector<std::uint64_t>{0, 0, 0, 1, 1, 0}));
```

頂点 0 から 5 へのパスは$0 \to 3 \to 4 \to 5$ と $0 \to 1 \to 2 \to 4 \to 5$ の 2 通りです。[列挙の使用例](../Examples/near_tree_simple_paths_example.cpp)では元の辺の費用を足す方法と、指定した長さのパスを 1 本だけ取り出す方法を示します。

[本体](../Graph/Near_Tree_Simple_Paths.cpp)・[AtCoder Verify](../Verify/current/submissions/near_tree_simple_paths.cpp)

[アルゴリズム解説](algorithms/near_tree_simple_paths.md)
