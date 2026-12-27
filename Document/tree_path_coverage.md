# 木の根からのパスが覆う辺の重み

根付き木で $k$ 個の頂点を選び、根からそれぞれの頂点へパスを引きます。得点はパスが通る辺の重みの合計に、選んだ頂点ごとの利得を足した値です。複数のパスが通る辺も一度だけ数え、得点の最大値を全ての $k$ について求めます。

## `maximum_tree_path_coverage`

```text
TreePathCoverage maximum_tree_path_coverage(
    int n, std::span<const TreePathCoverageEdge> edges,
    int root = 0, std::span<const std::int64_t> rewards = {});
```

- `n` は頂点数です。頂点番号は $0$ 始まりで、根 `root` も選べます。空の木では `root=0` とします。
- `TreePathCoverageEdge{from, to, weight=1}` で無向辺を1本ずつ渡します。重みは非負の `std::int64_t` です。
- `rewards` は長さ $n$ の `std::int64_t` の列です。値が負でも構いません。空なら全て 0 とします。通過するだけの頂点には利得が付きません。

戻り値 `TreePathCoverage` は次の2列を持ちます。

| メンバー | 意味 |
| --- | --- |
| `std::vector<std::int64_t> scores` | `scores[k]` は異なる $k$ 頂点を選ぶときの最大値。`scores[0]` は 0 |
| `std::vector<int> order` | $n$ 頂点の順列。先頭 $k$ 個を選ぶと `scores[k]` を達成する |

入力は変更しません。時間と作業領域は64ビット固定でともに $O(n+1)$ です。いずれかの最大値が `std::int64_t` に収まらない場合は `std::overflow_error` を送出します。通常版では範囲外の頂点番号に `std::out_of_range`、木の形や長さの不整合と負の辺に `std::invalid_argument` を使います。入力の不備が複数あるときは、どの例外が先になるかは決めていません。`SKIP_RUNTIME_CHECKS` を定義しても、得点の範囲は検査します。

## 使用例

```cpp
using Edge = sirkit::TreePathCoverageEdge;
const std::array edges{Edge{0, 1, 5}, Edge{1, 2, 4}, Edge{1, 3, 3}, Edge{0, 4, 6}};
const auto [scores, order] = sirkit::maximum_tree_path_coverage(5, edges);
assert(scores[2] == 15);
assert(order[0] == 2 && order[1] == 4);
```

頂点 2 と 3 に向かうパスは辺 $(0,1)$ を共有するため、合計は $5+4+3=12$ です。頂点 2 と 4 なら $5+4+6=15$ になります。

[本体](../Graph/Tree_Path_Coverage.cpp)・[利得も指定する使用例](../Examples/tree_path_coverage_example.cpp)・[AtCoder Verify](../Verify/current/submissions/tree_path_coverage.cpp)

[アルゴリズム解説](algorithms/tree_path_coverage.md)
