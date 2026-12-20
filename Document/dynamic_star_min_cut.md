# スターの辺を更新する全域最小カット

固定した無向グラフに中心頂点を一つ追加し、中心と元の各頂点を辺で結びます。更新できるのは、中心から伸びる辺（スター辺）の重みです。グラフ全体を空でない2組に分けたときに、組をまたぐ辺の重みの和が最小でいくつになるかを返します。[本体](../Graph/Dynamic_Star_Min_Cut.cpp)

## 初期化

```cpp
sirkit::DynamicStarMinCut cut(n, edges, star);
```

| 引数 | 渡す値 |
| --- | --- |
| `n` | 元の頂点数。`1 <= n <= INT_MAX / 2`。元の頂点番号は `0` から `n-1`、中心は `n` |
| `edges` | 元の辺を `sirkit::DynamicStarCutEdge{u, v, weight}` で並べた列。平行辺の重みは足し合わせ、自己辺は無視 |
| `star` | `star[v]` が辺 `(v,n)` の重みとなる長さ `n` の列。省略するか、空の列を渡すと、すべて0 |

重みの型は `std::uint64_t` です。`edges` と `star` には要素型の合う `std::array` や `std::vector` を渡せます。構築後に入力を保持する必要はありません。

## 使い方

元の2頂点を重み5の辺で結びます。最初は中心から出る辺の重みがどちらも0なので、中心だけを切り離す費用は0です。

```cpp
const std::array edges{sirkit::DynamicStarCutEdge{0, 1, 5}};
sirkit::DynamicStarMinCut cut(2, edges);
const auto a = cut.set_star_weight(0, 2);   // 2。中心を切り離す
const auto b = cut.set_star_weight(1, 10);  // 7。頂点0を切り離す
```

2回目の更新後に中心を切り離すと、費用は `2 + 10 = 12` です。頂点0だけを切り離すと、辺 `(0,1)` と辺 `(0,2)` の合計 `5 + 2 = 7` で済みます。

| 操作 | 戻り値 | 時間 |
| --- | --- | --- |
| `set_star_weight(v, weight)` | 辺 `(v,n)` の重みを `weight` に置き換えた後の全域最小カットの重み | $O(\log(n+1))$ |
| `minimum_cut()` | 現在の全域最小カットの重み | $O(1)$ |
| `star_weight(v)` | 現在の辺 `(v,n)` の重み | $O(1)$ |
| `size()` | 中心を除いた頂点数 | $O(1)$ |

コピーは $O(n)$ 時間で作れ、コピー後は独立に更新できます。ムーブ構築は $O(1)$ 時間です。

## 入力条件と例外

- 頂点数が範囲外なら `std::length_error` を送出します。
- 入力検査が有効な場合、頂点番号が範囲外なら `std::out_of_range`、空でない `star` の長さが違えば `std::invalid_argument` を送出します。
- 自己辺を除いたすべての辺の重みの総和が `std::uint64_t` の上限を超えると `std::overflow_error` を送出します。更新時は重みを変更する前に検査するため、例外が出た後も以前の状態を参照できます。

## 構築に必要な時間と領域

入力の辺数を $m$、自己辺と重み0の辺を取り除き、平行辺をまとめた後の辺数を $r$ とします。この処理をした後のグラフが森なら、構築は $O(m+n\log(n+1))$ 時間です。

一般の場合は $k=\min(n,2r)$、$D=\max(2,r/\max(1,k))$ として、$O(m+n\log(n+1)+kr(1+\log_D(k+1)))$ 時間です。例えば $r=O(n)$ なら $O(m+n^2\log(n+1))$、$r=\Theta(n^2)$ なら $O(m+n^3)$ が上界です。構築中は一時領域を $O(n+m)$ 使い、構築後は $O(n)$ の領域だけを保持します。

[実行できる使用例](../Examples/dynamic_star_min_cut_example.cpp)・[Library Checker Verify](../Verify/current/submissions/dynamic_star_min_cut.cpp)

[アルゴリズム解説](algorithms/dynamic_star_min_cut.md)
