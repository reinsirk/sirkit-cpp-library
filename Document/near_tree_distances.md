# 木に近い無向グラフの最短距離

`sirkit::NearTreeDistances` は、各辺の長さが 1 の無向グラフで、2 頂点間の最短距離を繰り返し求めます。木に少数の辺を加えたグラフに向いています。

## `NearTreeDistances`

```text
NearTreeDistances(int n, std::span<const std::pair<int, int>> edges);
```

頂点数 `n` と、各辺の両端を並べた `edges` を渡します。頂点番号は $0$ 以上 $n$ 未満です。非連結グラフ、自己ループ、多重辺も扱えます。構築後は入力の辺列を変更したり破棄したりできます。

$n<0$ の場合や、構築に必要な距離表の要素数が配列の上限を超える場合は `std::length_error` を送出します。通常版で辺の端点か `distance` の引数が範囲外の場合は `std::out_of_range` です。`SKIP_RUNTIME_CHECKS` を定義すると頂点番号の検査を省きます。

連結成分 $i$ の頂点数を $n_i$、辺数を $m_i$、全域木に入らない辺の本数を $k_i=m_i-n_i+1$ とします。グラフ全体の辺数を $m$ とすると、構築には $O(\sum_i(k_i+1)(n_i+m_i))$ 時間と $O(m+\sum_i(k_i+1)n_i)$ 領域を使います。

## `size`

```text
int size() const noexcept;
```

構築時に指定した頂点数を $O(1)$ 時間で返します。

## `distance`

```text
int distance(int from, int to) const;
```

`from` から `to` までの最短路の辺数を返します。同じ頂点なら `0`、別の連結成分なら `-1` です。

同じ成分 $i$ にあるときの時間は $O(k_i+1)$ です。$k_i\le 17$ なら $O(1)$ 時間で答えます。別の成分にあるときも $O(1)$ 時間です。

## 使用例

```cpp
using Edge = std::pair<int, int>;
const std::array edges{Edge{0, 1}, Edge{1, 2}, Edge{2, 3}, Edge{3, 4}, Edge{4, 5}, Edge{1, 4}, Edge{3, 5}};
const sirkit::NearTreeDistances distances(7, edges);
assert(distances.size() == 7);
assert(distances.distance(0, 5) == 3);
assert(distances.distance(0, 6) == -1);
```

頂点 0 から 5 へは $0 \to 1 \to 4 \to 5$ と進めます。頂点 6 は孤立しています。

[本体](../Graph/Near_Tree_Distances.cpp)・[使用例](../Examples/near_tree_distances_example.cpp)・[AtCoder Verify](../Verify/current/submissions/near_tree_distances.cpp)

[アルゴリズム解説](algorithms/near_tree_distances.md)
