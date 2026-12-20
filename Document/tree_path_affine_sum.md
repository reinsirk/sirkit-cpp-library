# 木のパス上のアフィン合成の総和

木の全頂点から1つの頂点へ値を集め、その総和を求めます。辺を通るたびに使うのは、進む向きに応じた式 $x \mapsto ax+b$ です。頂点の値と辺の式は後から変更できます。[本体](../Graph/Tree_Path_Affine_Sum.cpp)

集める先が頂点0に決まっているなら `all_prod()`、照会ごとに変えるなら `sum_from(root)` を使います。

## `TreePathAffineSum`

```text
TreePathAffineSum(std::span<const T> values, std::span<const Edge> edges);
```

頂点数を $n$ とします。辺の順番は自由で、根を決めておく必要はありません。

- `values[v]` は頂点 `v` の初期値です。`std::vector` を渡すと要素型 `T` を推論できます。
- `edges[id]` は辺 `id` です。頂点と辺の番号はともに0始まりです。
- `Edge{u, v, toward_u, toward_v}` は無向辺です。`toward_u` は $v$ から $u$ へ進むときの式、`toward_v` は $u$ から $v$ へ進むときの式です。
- `Affine{mul, add}` は $x \mapsto \mathrm{mul}\,x+\mathrm{add}$ を表します。両方向の式は独立で、逆写像を用意する必要はありません。

`T` には0・1・頂点数を表す整数から構築でき、加算と乗算ができる型を使います。整数型では中間結果も型に収めてください。法付きの計算には `modint` などが使えます。計算量は `T` の演算とコピーを $O(1)$ として示します。

入力は1本の木、または頂点も辺もない空の木です。頂点数が `INT_MAX / 5` を超えると `std::length_error` を投げます。通常版では、辺数・端点・木の形が不正なら `std::invalid_argument`、構築後の操作で範囲外の番号を指定すると `std::out_of_range` を投げます。

構築の計算量は時間 $O(n\log(n+1))$、領域 $O(n)$ です。構築後は元の配列を破棄できます。コピー先は独立した木を持ち、ムーブ後の元は空になります。

## `size`

```text
int size() const noexcept;
```

頂点数を $O(1)$ で返します。

## `set_vertex`

```text
void set_vertex(int v, const T &value);
```

頂点 `v` の値を置き換えます。$O(\log(n+1))$ 時間です。

## `set_edge`

```text
void set_edge(int id, const Affine &transform);
void set_edge(int id, const Affine &toward_u, const Affine &toward_v);
```

辺 `id` の式を置き換えます。式が1つなら両方向に使い、2つなら構築時の端点 `u`、`v` に向かう順で指定します。$O(\log(n+1))$ 時間です。

## `sum_from`

```text
T sum_from(int root) const;
```

各頂点から `root` へ向かう順に辺の写像を適用し、結果を合計します。`root` 自身の値も含めます。$O(\log(n+1))$ 時間です。

## `all_prod`

```text
T all_prod() const;
```

頂点 `0` への総和を $O(1)$ で返します。空の木では `T{0}` です。

## 使用例

```cpp
using Tree = sirkit::TreePathAffineSum<std::int64_t>;
const std::array<std::int64_t, 2> values{7, 10};
const std::array edges{Tree::Edge{0, 1, {2, 6}, {3, 4}}};
Tree tree(values, edges);
assert(tree.all_prod() == 33);    // 0へ集める。7 + (2*10 + 6)
assert(tree.sum_from(1) == 35);   // 1へ集める。(3*7 + 4) + 10
tree.set_edge(0, {1, 0});        // 両方向とも値を変えずに渡す。
tree.set_vertex(0, 8);
assert(tree.sum_from(1) == 18);
```

[使用例](../Examples/tree_path_affine_sum_example.cpp)・[任意根のVerify](../Verify/current/submissions/tree_path_affine_sum.cpp)・[根固定のVerify](../Verify/current/submissions/tree_path_affine_sum_fixed_root.cpp)

[アルゴリズム解説](algorithms/tree_path_affine_sum.md)
