# 辺の重みを更新できる木の直径

木の形を固定したまま、辺の重みを変更できます。各時点で、最も離れた2頂点とその距離を取得できます。

## `DynamicWeightedTreeDiameter`

```text
DynamicWeightedTreeDiameter(int n, const std::vector<DynamicDiameterEdge>& edges);
```

頂点数は $n \ge 1$、頂点番号は $0$ から $n-1$ です。`DynamicDiameterEdge{from, to, weight}` で無向辺を指定します。両端は `int`、重みは非負の `std::int64_t` です。辺番号は入力順に $0$ から $n-2$ です。

構築後に入力を破棄できます。構築とコピーはそれぞれ $O(n)$ 時間・領域です。コピーは互いに独立です。ムーブ構築は $O(1)$ 時間で、移動元の頂点数は0になります。

## `size`

```text
int size() const noexcept;
```

頂点数を $O(1)$ 時間で返します。

## `edge_weight`

```text
std::int64_t edge_weight(int id) const;
```

辺 `id` の現在の重みを $O(1)$ 時間で返します。

## `set_edge_weight`

```text
void set_edge_weight(int id, std::int64_t w);
```

辺 `id` の重みを非負の `w` に置き換えます。増減のどちらにも対応します。更新は $O(\log(n+1))$ 時間です。

## `diameter`

```text
DynamicDiameterResult diameter() const;
```

`DynamicDiameterResult{length, from, to}` を $O(1)$ 時間で返します。`length` は直径の長さ、`from` と `to` はその両端の頂点番号です。最遠点対が複数ある場合はそのうちの1組を返します。両端の順序は未指定で、直径が0なら同じ頂点を返すことがあります。

直径が `std::int64_t` に収まらない場合は、この操作で `std::overflow_error` を送出します。その後も重みを更新でき、直径が範囲内に戻れば再び取得できます。移動元での呼び出しは `std::logic_error` になります。

## 入力の検査

通常版では頂点番号や辺番号が範囲外なら `std::out_of_range`、木にならない入力や負の重みには `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義した場合も、直径の上限と移動元での直径取得は検査します。

## 使用例

```cpp
sirkit::DynamicWeightedTreeDiameter tree(4, {{0, 1, 4}, {1, 2, 2}, {1, 3, 1}});
auto before = tree.diameter(); // 0 と 2 の距離は 6
tree.set_edge_weight(2, 7);   // 1 と 3 を結ぶ辺の重みを変更
auto after = tree.diameter();  // 0 と 3 の距離は 11
```

[本体](../Graph/Dynamic_Weighted_Tree_Diameter.cpp)・[実行例](../Examples/dynamic_weighted_tree_diameter_example.cpp)・[ABC460 F の提出用コード](../Verify/current/submissions/dynamic_weighted_tree_diameter.cpp)・[CEOI 2019 のローカル検証](../Verify/current/submissions/dynamic_weighted_tree_diameter_local.cpp)

[アルゴリズム解説](algorithms/dynamic_weighted_tree_diameter.md)
