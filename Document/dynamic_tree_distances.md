# 辺や頂点の重みを変更できる木のパス和

無向木や森の形を固定して、重みを更新しながら2頂点を結ぶパスの和を求めます。道路の長さのように辺に重みがある場合は `DynamicTreeDistances`、頂点ごとに値がある場合は `DynamicTreeVertexSums` を使います。[本体](../Graph/Dynamic_Tree_Distances.cpp)

## 共通の入力

頂点番号は `0` から `n-1` です。各辺は端点を一組だけ渡します。閉路、自己ループ、多重辺を含まない無向森が対象です。指定した `root` を含む成分はその頂点を根にし、ほかの成分はそれぞれ最小番号の頂点を根にします。空の森は `root = 0` で構築できます。

重み型 `T` は既定で `std::int64_t` です。`bool` を除く64ビット以下の整数型を使えます。負の重みを使う場合は符号付き型を指定します。和と加算は型のビット幅で周回するので、通常の整数の和が必要なら結果が型の範囲に収まるようにします。

## 辺の重みを集計する DynamicTreeDistances

### 構築

```text
DynamicTreeDistances(int n, std::span<const Edge> edges, int root = 0);
```

`Edge` は `DynamicTreeDistanceEdge<T>` の別名です。各辺を `{from, to, weight}` で渡します。辺番号は入力順の0始まりです。たとえば入力で3番目の辺は、端点の大小や根に関係なく辺番号 `2` です。`std::vector` を渡すと `T` を推論できます。

構築時間と保持領域は $B=\lceil n/32\rceil$ として $O(n+B\log(B+1))$ です。

### 辺重みの更新と取得

```text
void set_weight(std::size_t id, T weight);
T weight(std::size_t id) const;
```

`set_weight` は辺番号 `id` の重みを指定した値に置き換えます。現在値に差分を足したいときは `set_weight(id, weight(id) + delta)` と書けます。足し算が `T` に収まることを確認してください。辺番号は `id < edge_count()` の範囲です。更新は $O(\log(n+1))$、取得は $O(1)$ です。

### 根からの距離と2頂点間の距離

```text
T root_distance(int vertex);
std::optional<T> distance(int u, int v);
```

`root_distance` は頂点が属する成分の根からの辺重みの和を返します。`distance` は2頂点を結ぶパスの辺重みの和を返します。同じ頂点を両端に指定すると `0`、異なる成分なら `std::nullopt` です。どちらも $O(\log(n+1))$ です。

### 頂点数と辺数

```text
std::size_t size() const noexcept;
std::size_t edge_count() const noexcept;
```

それぞれ頂点数と辺数を $O(1)$ で返します。

## 頂点の重みを集計する DynamicTreeVertexSums

### 構築

```text
DynamicTreeVertexSums(std::span<const T> weights,
                      std::span<const std::pair<int, int>> edges,
                      int root = 0);
```

`weights[v]` が頂点 `v` の初期値です。頂点数は `weights.size()` で決まり、各辺は端点だけを渡します。`weights` を `std::vector` で渡すと `T` を推論できます。構築時間と保持領域は辺版と同じです。

### 頂点重みの加算と取得

```text
void add_weight(int vertex, T amount);
T weight(int vertex) const;
```

`add_weight` は現在の頂点重みに `amount` を足します。加算は $O(\log(n+1))$、取得は $O(1)$ です。

### 2頂点間の頂点重みの和

```text
std::optional<T> path_sum(int u, int v);
```

両端を含むパスの頂点重みを合計します。同じ頂点を両端に指定するとその頂点の重み、異なる成分なら `std::nullopt` です。照会は $O(\log(n+1))$ です。

### 頂点数

```text
std::size_t size() const noexcept;
```

頂点数を $O(1)$ で返します。

## 使用例

入力順に辺 `0–1`、`1–2` を登録し、2本目の重みを `6` から `8` に変更します。頂点 `3` は孤立しているので `0` からの距離はありません。

```cpp
const std::array edges{sirkit::DynamicTreeDistanceEdge<>{0, 1, 4},
                       sirkit::DynamicTreeDistanceEdge<>{1, 2, 6}};
sirkit::DynamicTreeDistances<> tree(4, edges);
tree.set_weight(1, 8);
const auto total = tree.distance(0, 2);        // 4 + 8 = 12
const auto missing = tree.distance(0, 3);      // std::nullopt
const auto same_vertex = tree.distance(2, 2);  // 0
```

ABC294 Gでは頂点も辺も1始まりで渡されます。入力の辺は並べ替えずに登録し、端点とクエリの番号から1を引きます。クエリで渡された長さはそのまま `set_weight` に渡せます。問題のグラフは連結なので、距離照会の結果には常に値が入ります。[ABC294 Gの問題文](https://atcoder.jp/contests/abc294/tasks/abc294_g)・[辺重みのVerify](../Verify/current/submissions/dynamic_tree_distances.cpp)

頂点重みが `{2, 3, 5}` のパス `0–1–2` で `add_weight(1, 4)` を実行すると、`path_sum(0, 2)` は `2 + 7 + 5 = 14` です。[使用例](../Examples/dynamic_tree_distances_example.cpp)・[頂点重みのVerify](../Verify/current/submissions/dynamic_tree_vertex_sums.cpp)

[アルゴリズム解説](algorithms/dynamic_tree_distances.md)
