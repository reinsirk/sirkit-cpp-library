# 無向多重グラフの長さ別の単純閉路数

20 頂点以下の無向グラフで、出発点に戻るまで同じ頂点を 2 度通らない閉路を数えます。閉路の長さは通る辺の本数です。長さ 3 の個数なら三角形の数、長さ $n$ の個数なら全 $n$ 頂点を通る閉路の数が分かります。

## `simple_cycle_counts_by_length`

```text
std::vector<int> simple_cycle_counts_by_length(
    int n, std::span<const std::pair<int, int>> edges, int mod = 998244353);
```

戻り値は長さ $n+1$ の列です。添字 $i$ に長さ $i$ の単純閉路の個数を `mod` で割った余りが入ります。添字 0 の値は 0 です。$n\ge 1$ なら添字 1 の値も 0 です。

- `n` は頂点数、`edges` は無向辺の両端を並べた列です。辺の両端はどちらの順でも指定できます。
- 辺は入力順に区別します。両端が同じ 2 本の平行辺を使うと長さ 2 の閉路が 1 個できます。自己ループは無視します。
- 辺の集合が同じなら、出発点を変えたり逆向きに進んだりしても同じ閉路です。

$0\le n\le 20$ を満たさないときは `std::length_error`、`mod` が 0 以下のときは `std::invalid_argument` を送出します。偶数の法も指定できます。

頂点番号は 0 以上 $n$ 未満です。通常版では範囲外の端点に対して `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` で省略するのは端点の検査だけです。

辺数を $m$ とすると、時間は $O(m+n^2 2^n+1)$、作業領域は $O(n 2^n+1)$ です。

## 使用例

```cpp
using Edge = std::pair<int, int>;
const std::array edges{Edge{0, 1}, Edge{0, 1}, Edge{1, 2}, Edge{2, 0}};
const auto counts = sirkit::simple_cycle_counts_by_length(3, edges);
assert((counts == std::vector<int>{0, 0, 1, 2}));
```

頂点 0 と 1 を結ぶ 2 辺で長さ 2 の閉路が 1 個できます。三角形ではこの 2 辺のどちらかを選ぶため、長さ 3 の閉路は 2 個です。

[本体](../Graph/Simple_Cycle_Counts.cpp)・[使用例](../Examples/simple_cycle_counts_example.cpp)・[AtCoder Verify](../Verify/current/submissions/simple_cycle_counts.cpp)

[アルゴリズム解説](algorithms/simple_cycle_counts.md)
