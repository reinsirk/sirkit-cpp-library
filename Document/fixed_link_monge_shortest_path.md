# 辺数固定 Monge 最短路

頂点が `0, …, n-1` と並び、小さい番号から大きい番号へすべての辺がある有向グラフで、始点 `0` から終点 `n-1` へちょうど `k` 本の辺を通る最短路を求めます。辺の重みをコールバックで渡すので、すべての辺を列挙する必要はありません。

## `fixed_link_monge_shortest_path(n, k, cost)`

```text
template <class Cost, class T = std::remove_cvref_t<std::invoke_result_t<Cost &, int, int>>>
    requires (!std::is_integral_v<T> || std::is_signed_v<T>)
FixedLinkMongePath<T> fixed_link_monge_shortest_path(int n, int k, Cost cost)
```

戻り値の `weight` は最小の重みの合計、`vertices` は始点と終点を含む長さ `k+1` の頂点列です。最適経路が複数あれば、そのうち1つを返します。頂点が1つなら `k=0` で重み0と頂点列 `{0}` を返し、このとき `cost` は呼びません。

`n >= 2` のときは `1 <= k < n` が必要です。頂点数と辺数が条件を満たさない場合、入力検査が有効なら `std::invalid_argument` を送出します。

`cost(a,b)` は `0 <= a < b < n` の辺の重みです。同じ辺には毎回同じ重みを返してください。負の重みも使えます。任意の $0\le a<b<c<d<n$ で次の不等式が必要です。

$$
\operatorname{cost}(a,c)+\operatorname{cost}(b,d)
\le \operatorname{cost}(a,d)+\operatorname{cost}(b,c).
$$

呼び出し側で Monge 条件を保証します。重み型 `T` は `T{}` が0を表し、加減算と順序比較を正確に行えるものを使います。整数型は符号付きに限ります。最小の合計に加え、探索で使う重みの差や各辺に共通の値を足した経路の重みも `T` に収めてください。

`n >= 2` について $h=\min(k-1,n-1-k)$ とします。重みの取得と `T` の演算が定数時間なら、時間は $O(n\log(h+2))$、戻り値を含む領域は $O(n)$ です。辺数1なら直通辺を、辺数 `n-1` なら全頂点を順に通る経路を返します。

## 使用例

```cpp
const auto path = sirkit::fixed_link_monge_shortest_path(7, 3, [](int from, int to) {
    const auto length = static_cast<std::int64_t>(to - from);
    return length * length;
});
// path.weight == 12, path.vertices == {0, 2, 4, 6}
```

[使用例](../Examples/fixed_link_monge_shortest_path_example.cpp) · [ABC355 G の Verify](../Verify/current/submissions/fixed_link_monge_shortest_path_baseball.cpp) · [辺数制約のない Monge 最短路](monge_shortest_paths.md)

[アルゴリズム解説](algorithms/fixed_link_monge_shortest_path.md)
