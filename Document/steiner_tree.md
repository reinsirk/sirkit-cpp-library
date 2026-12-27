# 最小シュタイナー木

非負の重みを持つ無向グラフで、指定した頂点をすべて結ぶ木の最小費用と、その木に使う辺を求めます。指定していない頂点も経由でき、結びたい頂点が少ない場合に適しています。

## `minimum_steiner_tree`

```text
std::optional<SteinerTree> minimum_steiner_tree(
    int n, std::span<const SteinerTreeEdge> edges, std::span<const int> terminals);
```

頂点数 `n`、無向辺の列 `edges`、結びたい頂点の列 `terminals` を渡します。頂点番号は `[0, n)` です。辺は `SteinerTreeEdge{from, to, weight}` の順に指定し、重み `weight` は非負の `std::int64_t` とします。自己辺と多重辺も使えます。

戻り値の `cost` は最小費用、`edge_ids` は選んだ辺の `edges` 内での添字を格納した `std::vector<std::size_t>` です。辺の順序は任意です。指定頂点をすべて結べないときは `std::nullopt` を返します。重複を除いた指定頂点が0個または1個なら費用は0で、辺の列は空です。

```cpp
const std::array<sirkit::SteinerTreeEdge, 3> edges{{{0, 1, 1}, {1, 2, 2}, {0, 2, 7}}};
const std::array terminals{0, 2};
const auto tree = sirkit::minimum_steiner_tree(3, edges, terminals);
assert(tree && tree->cost == 3 && tree->edge_ids.size() == 2);
```

この例では頂点1を経由し、添字0と1の辺を使います。

最小費用が `std::int64_t` の上限と等しい解も扱えます。上限を超えたときの例外は `std::overflow_error` です。`n` が負の場合や、部分集合のビットマスクまたは表が大きすぎる場合は `std::length_error` を送出します。

通常版では、頂点番号が範囲外なら `std::out_of_range`、重みが負なら `std::invalid_argument` を送出します。重複を除いた指定頂点が1個以下のときは辺を検査しません。

頂点数を $n$、辺数を $m$、指定頂点の入力数を $T$、異なる指定頂点の数を $k$ とします。$k\ge 2$ のとき $b=k-1$ として、時間は $O(T+3^b n+2^b(n+m)\log(n+m+1))$、追加領域は $O(2^b n+m)$ です。$k\le 1$ のときは $O(T+1)$ 時間、$O(1)$ 追加領域です。

`SIRKIT_DISABLE_SIMD` を定義すると、AVX2向けの処理とCPU判定を除外できます。

[使用例](../Examples/steiner_tree_example.cpp) ／ [Verify](../Verify/current/submissions/minimum_steiner_tree.cpp) ／ [Dreyfus–Wagnerの原論文](https://doi.org/10.1002/net.3230010302)

[固定端点に1頂点または2頂点を追加する場合](steiner_tree_extension.md)は、候補ごとの最小費用をまとめて求められます。

[アルゴリズム解説](algorithms/steiner_tree.md)
