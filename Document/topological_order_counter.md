# トポロジカル順序の数え上げ

有向辺 $(u,v)$ ごとに頂点 $u$ が $v$ より先に来るような順列を数えます。頂点は $0$ から $n-1$ です。多重辺は同じ制約を表します。自己ループなどの閉路があれば 0 通り、頂点がなければ空の順列 1 通りです。

正確な個数や辞書順の順位を調べるには `TopologicalOrderCounter` を使います。個数を素数で割った余りだけが必要なら、弱連結成分ごとに計算する `count_topological_orders_mod` を使えます。

## `TopologicalOrderCounter`

```text
explicit TopologicalOrderCounter(int n, std::span<const std::pair<int, int>> edges)
int size() const noexcept
std::uint64_t count() const noexcept
```

$0\le n\le 20$ と辺の列を渡します。`size()` は頂点数、`count()` は順列の総数です。どちらも $O(1)$ 時間で取得できます。構築後に入力を保持する必要はありません。コピーは独立し、移動元は頂点数 0 に戻ります。

辺数を $m$ とすると、構築には最悪 $O(1+m+n2^n)$ 時間、$O(n+2^n)$ 領域を使います。実際は先後関係を使って状態を圧縮します。各鎖の長さに 1 を加えた数の積を $S$、そのうち到達する状態数を $D$ とすると、構築は $O(1+m+n^2+S+nD)$ 時間、$O(n+S)$ 領域です。

## `order_at`、`rank`、`prefix_range`

```text
std::optional<std::vector<int>> order_at(std::uint64_t k) const
std::optional<std::uint64_t> rank(std::span<const int> order) const
std::optional<std::pair<std::uint64_t, std::uint64_t>> prefix_range(std::span<const int> prefix) const
```

順位は頂点番号の辞書順で 0 始まりです。いずれも $O(1+n^2)$ 時間です。

- `order_at(k)` は第 $k$ 番目の順列を返します。`k >= count()` なら `std::nullopt` です。
- `rank(order)` は順列の順位を返します。全頂点を 1 回ずつ使い、辺の制約を満たす場合だけ値があります。
- `prefix_range(prefix)` は指定した列で始まる順列の順位を半開区間 $[l,r)$ で返します。該当する順列は $r-l$ 通りです。1 通りもないときは `std::nullopt` です。空の列を指定すると、閉路がなければ全順位が対象になります。

例えば、頂点 1 は 0 と 2 の両方より先に置くとします。順列は `[1,0,2]` と `[1,2,0]` の 2 通りです。先頭が 1 という指定では両方が残り、続けて 2 を指定すると後者だけが残ります。

```cpp
const std::vector<std::pair<int, int>> edges{{1, 0}, {1, 2}};
const sirkit::TopologicalOrderCounter orders(3, edges);
assert(orders.count() == 2);
assert(orders.order_at(0).value() == std::vector({1, 0, 2}));
assert(orders.rank(std::vector<int>{1, 2, 0}) == 1);
const auto range = orders.prefix_range(std::vector<int>{1, 2});
assert(range && range->first == 1 && range->second == 2);
assert(!orders.prefix_range(std::vector<int>{0}));
```

## `count_topological_orders_mod`

```text
template <std::uint32_t Prime = 998244353>
std::uint32_t count_topological_orders_mod(int n, std::span<const std::pair<int, int>> edges)
```

非負の頂点数と辺の列を渡すと、順列の総数を `Prime` で割った余りを返します。法は `std::uint32_t` に収まる素数をコンパイル時に指定します。例えば 4 頂点の順列を数えて 3 で割った余りを求められます。法が頂点数以下でも使えます。

辺の向きを無視して連結成分に分けます。成分内で順列が一意に決まれば、その成分は 21 頂点以上でも扱えます。複数の順列を持つ成分は 20 頂点までです。グラフに閉路がある場合や、各成分の順列を混ぜる方法の総数が法の倍数になる場合は、この上限にかかわらず 0 を返します。

複数の順列を持つ各成分の頂点数を $s$ とします。時間は $O((1+n+m)\alpha(n+1)+\sum_s s2^s+\log \mathrm{Prime})$、領域は $O(1+n+m+\max_s 2^s)$ です。$\alpha$ は逆アッカーマン関数です。和は同じ大きさの成分も別々に数えます。

```cpp
const std::vector<std::pair<int, int>> edges{{0, 1}, {2, 3}};
assert(sirkit::count_topological_orders_mod(4, edges) == 6);
assert(sirkit::count_topological_orders_mod<3>(4, edges) == 0);
```

## 入力の検査

頂点数が対応範囲を外れると `std::length_error`、辺の端点が範囲外なら `std::out_of_range` です。`SKIP_RUNTIME_CHECKS` を定義すると端点の範囲検査を省きます。順位や接頭辞の照会で条件に合う順列がない場合は、検査を省いても `std::nullopt` を返します。

必要な順列が少数なら [トポロジカル順序の列挙](enumerate_topological_orders.md) も使えます。1 通り求めるだけなら [トポロジカルソート](topological.md) を参照してください。

[使用例](../Examples/topological_order_counter_example.cpp) · [Verify](../Verify/current/submissions/topological_order_counter.cpp) · [ABC041 D](https://atcoder.jp/contests/abc041/tasks/abc041_d)

[アルゴリズム解説](algorithms/topological_order_counter.md)
