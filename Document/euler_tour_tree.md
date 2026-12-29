# Euler Tour Tree

頂点に値を持つ森で、辺を追加・削除しながら、連結成分や部分木の和を求められます。頂点を一つ指定して値を加えたり、連結成分や部分木の全頂点に同じ値を加えたりできます。辺 `(v,p)` で指定する部分木は、その辺を取り除いたときに `v` が属する連結成分です。

`EulerTourTree` に初期値を `std::vector` で渡すと、要素の型からテンプレート引数を推論できます。

```cpp
sirkit::EulerTourTree<> forest(3);
forest.link(0, 1);
forest.link(1, 2);
forest.subtree_add(1, 0, 4);
auto from_one = forest.subtree_sum(1, 0); // 8
auto from_zero = forest.subtree_sum(0, 1); // 0
forest.cut(1, 2);
```

頂点番号は0始まりです。通常版では範囲外の頂点を指定すると `std::out_of_range` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると頂点番号の検査を省きます。

型 `T` の既定値は `std::int64_t` です。`T{}` を単位元とし、加える順序によらず和が決まる `+=` を使います。`delta * T(k)` は `delta` を `k` 回加えた値を表します。計算の途中の値も `T` で表せるようにしてください。操作中の `T{}` と `T(k)` の構築、演算、代入で例外を送出しないことが必要です。

## `EulerTourTree`

```text
explicit EulerTourTree(int n, std::span<const T> initial = {});
EulerTourTree(int n, std::span<const T> initial, std::span<const std::pair<int, int>> edges);
EulerTourTree(const EulerTourTree &other);
EulerTourTree(EulerTourTree &&other);
```

$n$ 頂点の森を作ります。辺を指定しなければ、最初はすべて孤立点です。初期値 `initial` は頂点番号順に並べます。省略するか空の列を渡すと、全頂点の初期値が `T{}` になります。

初期の辺をまとめて渡した場合も構築は $O(n+1)$ 時間・領域です。`edges` には無向の森を指定してください。自己辺、重複辺、閉路を含めることはできません。

- $n$ が負、または $3n-2$ が `int` に収まらなければ `std::length_error` を送出します。$n=0$ も扱えます。
- `initial` の長さが $0$ でも $n$ でもない場合や、辺の本数が $\max(0,n-1)$ を超える場合は `std::invalid_argument` を送出します。
- 通常版では、閉路を見つけた場合も `std::invalid_argument` を送出します。`SKIP_RUNTIME_CHECKS` を定義すると、この検査を省きます。

コピーは $O(n+1)$ 時間で、コピー後は互いに独立して更新できます。移動は $O(1)$ 時間で、移動元は空の森になります。

移動コンストラクタには `noexcept` が付いていません。複数の森を `std::vector` に入れると、領域の再確保時に、それまでに入れた森がコピーされることがあります。森の数が分かっていれば、最初に `reserve` でその個数分の領域を確保できます。

## `operator=`

```text
EulerTourTree &operator=(EulerTourTree other) noexcept;
```

引数で置き換えます。コピーまたは移動で引数を構築する時間に加え、代入前の森の破棄に $O(n+1)$ 時間がかかります。

## `swap`

```text
void swap(EulerTourTree &other) noexcept;
```

2つの森を $O(1)$ で交換します。

## `size`

```text
int size() const noexcept;
```

頂点数を $O(1)$ で返します。

## `component_count`

```text
int component_count() const noexcept;
```

連結成分数を $O(1)$ で返します。

## `connected`

```text
bool connected(int u, int v);
```

2頂点が同じ成分なら `true`。償却 $O(\log(n+1))$ です。

## `link`

```text
bool link(int u, int v);
```

別成分を1辺で結べば `true`、同じ成分なら `false`。償却 $O(\log(n+1))$ です。

## `cut`

```text
bool cut(int u, int v);
```

辺を削除できれば `true`、辺がなければ `false`。償却 $O(\log(n+1))$ です。

## `get`

```text
T get(int v);
```

頂点の値を償却 $O(\log(n+1))$ 時間で返します。一括加算（`component_add`、`subtree_add`）をまだ使っていない森では $O(1)$ 時間です。コピーや移動でもこの状態を引き継ぎます。

## `add`

```text
void add(int v, const T &delta);
```

頂点の値に加算します。償却 $O(\log(n+1))$ です。

## `component_sum`

```text
T component_sum(int v);
```

連結成分の和を返します。償却 $O(\log(n+1))$ です。

## `component_add`

```text
void component_add(int v, const T &delta);
```

連結成分の全頂点に加算します。償却 $O(\log(n+1))$ です。

## `subtree_sum`

```text
std::optional<T> subtree_sum(int v, int parent);
```

辺 `(v,parent)` から見た `v` 側の和を返します。辺がなければ `std::nullopt`。償却 $O(\log(n+1))$ です。

## `subtree_add`

```text
bool subtree_add(int v, int parent, const T &delta);
```

辺 `(v,parent)` から見た `v` 側の全頂点に加算します。辺がなければ `false`、成功時は `true`。償却 $O(\log(n+1))$ です。

[使用例](../Examples/euler_tour_tree_example.cpp) ／ [点加算のVerify](../Verify/current/submissions/dynamic_tree_vertex_add_subtree_sum.cpp) ／ [部分木加算のVerify](../Verify/current/submissions/dynamic_tree_subtree_add_subtree_sum.cpp)

[アルゴリズム解説](algorithms/euler_tour_tree.md)
