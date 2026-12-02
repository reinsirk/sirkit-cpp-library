# トポロジカル順序の数え上げ

有向辺 `u → v` ごとに `u` が先に来る頂点順序を数えます。正確な個数と辞書順の順位を扱うAPIと、素数で割った余りを返すAPIがあります。

## 正確な個数と辞書順の順位

`TopologicalOrderCounter(n, edges)` に20以下の頂点数と、0始まりの端点の組を渡します。`count()` は順序の総数を `uint64_t` で返します。閉路があれば0通りです。頂点がなければ空の順序が1通りあります。

`order_at(k)` で辞書順の第 `k` 番目の順序を取り出せます。`rank(order)` は順序の辞書順順位を返します。順位は 0 始まりです。範囲外の順位や無効な順序には `nullopt` が返ります。

```cpp
const std::vector<std::pair<int, int>> edges{{1, 0}, {1, 2}};
const sirkit::TopologicalOrderCounter orders(3, edges);
assert(orders.count() == 2);
assert(orders.order_at(0).value() == std::vector({1, 0, 2}));
```

前計算は `O(n·2^n + m)` 時間・`O(2^n + n)` 領域です。個数の取得は `O(1)`、順位と順序の変換は `O(n²)` です。

## `count_topological_orders_mod`

```text
template <std::uint32_t Prime = 998244353>
std::uint32_t count_topological_orders_mod(int n, std::span<const std::pair<int, int>> edges);
```

順序の総数を `Prime` で割った余りを返します。法は `std::uint32_t` に収まる任意の素数です。`2` や `1000000007` も使え、頂点数が法以上でも計算できます。閉路があれば0、頂点がなければ1です。辺の重複は同じ先後制約として扱います。

辺の向きを無視して連結成分に分け、各成分の順序数と、成分の順序を混ぜる方法の数を掛けます。順序が一意の成分は21頂点以上でも扱えます。順序が複数ある成分は20頂点まで扱い、上限を超える成分があれば `std::length_error` を送出します。混ぜ方の数だけで余りが0と分かれば、その時点で0を返します。

頂点数を `n`、辺数を `m`、順序が複数ある各成分の頂点数を `s` とします。時間は `O((1+n+m)·α(n+1) + Σ s·2^s + log Prime)`、領域は `O(1+n+m+max 2^s)` です。 `α` は逆アッカーマン関数です。

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {2, 3}};
assert(sirkit::count_topological_orders_mod(4, edges) == 6);
assert(sirkit::count_topological_orders_mod<3>(4, edges) == 0);
```

必要な順序が少数なら [トポロジカル順序の列挙](enumerate_topological_orders.md) を使えます。

[使用例](../Examples/topological_order_counter_example.cpp) · [Verify](https://atcoder.jp/contests/abc041/tasks/abc041_d) · [トポロジカルソート](topological.md)

[アルゴリズム解説](algorithms/topological_order_counter.md)
