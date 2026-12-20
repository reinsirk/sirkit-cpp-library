# 木の距離区間と頂点の更新

木の形と辺の長さを固定し、指定した頂点からの距離が `[left, right)` に入る頂点を扱います。頂点自身までの距離は 0 です。

- 1 頂点の値を変え、条件を満たす頂点の値を合計するなら `VertexAddContourSum` を使います。
- 条件を満たす全頂点に同じ値を加え、1 頂点の値を読むなら `ContourAddVertexGet` を使います。

どちらも、初期値を `std::vector` で渡すと要素型を推論できます。

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const sirkit::TreeContourIndex index(3, edges);
sirkit::VertexAddContourSum<> sums(index);
sums.add(2, 7);
auto value = sums.sum(0, 1, 3);  // 7

sirkit::ContourAddVertexGet<> values(index);
values.add_range(0, 1, 3, 7);
auto point = values.get(2);  // 7
```

頂点番号は 0 始まりです。距離区間の端点は `std::int64_t` で、負の値も使えます。`left >= right` なら和は 0 で、区間に加算しても値は変わりません。距離が `INT64_MAX` 以上の頂点は、表せるどの半開区間にも入りません。

値の型 `T` の既定値は `std::int64_t` です。加法が可換で、`T{}` が単位元となる型を使います。`+=` と `-=` は例外を送出せず、途中の値も `T` で表せることが前提です。以下の計算量では値の演算とコピーを定数時間とします。

## `TreeContourIndex`

```text
TreeContourIndex(int n, std::span<const std::pair<int, int>> edges);
```

辺の長さをすべて1として無向木を前処理します。頂点数 $n$ は 0 以上で、$2n-1$ が `int` に収まる範囲です。空木では空の辺列を渡します。構築に $O(1+n\log(n+1))$ 時間・領域を使い、コピー間で前処理の結果を共有します。

木全体が道や星の場合、重みの有無にかかわらず、構築は $O(1+n)$ 時間・領域、各操作は $O(\log(n+1))$ 時間です。

## `TreeContourIndex::weighted`

```text
static TreeContourIndex weighted(int n, std::span<const TreeContourEdge> edges);
```

`TreeContourEdge{from, to, length}` を渡します。端点は `int`、長さは非負の `std::int64_t` です。計算量と前処理結果の共有方法は無重み版と同じです。

長さ 0 の辺でつながる頂点同士は、互いに距離 0 です。

```cpp
const std::array roads{sirkit::TreeContourEdge{0, 1, 0}, sirkit::TreeContourEdge{1, 2, 5}};
const auto index = sirkit::TreeContourIndex::weighted(3, roads);
sirkit::VertexAddContourSum sums(index, std::vector<int>{2, 3, 7});
const auto near_sum = sums.sum(0, 0, 5);  // 5。頂点 0, 1 が入り、距離 5 の頂点 2 は除く。
```

## `TreeContourIndex::size`

```text
int size() const noexcept;
```

頂点数を $O(1)$ で返します。

## `VertexAddContourSum`

```text
explicit VertexAddContourSum(TreeContourIndex index, std::span<const T> initial = {});
```

各頂点の初期値を番号順に渡します。省略または空の列ならすべて0です。$O(1+n\log(n+1))$ 時間・領域で、更新状態は独立に持ちます。

## `VertexAddContourSum::add`

```text
void add(int v, const T &delta);
```

頂点 `v` に `delta` を加えます。$O(\log^2(n+1))$ 時間です。

## `VertexAddContourSum::sum`

```text
T sum(int v, std::int64_t left, std::int64_t right) const;
```

距離区間の頂点値の総和を返します。$O(\log^2(n+1))$ 時間です。

## `ContourAddVertexGet`

```text
explicit ContourAddVertexGet(TreeContourIndex index, std::span<const T> initial = {});
```

各頂点の初期値を番号順に渡します。省略または空の列ならすべて0です。$O(1+n\log(n+1))$ 時間・領域で、更新状態は独立に持ちます。

## `ContourAddVertexGet::add_range`

```text
void add_range(int v, std::int64_t left, std::int64_t right, const T &delta);
```

距離区間に含まれる各頂点に `delta` を加えます。$O(\log^2(n+1))$ 時間です。

## `ContourAddVertexGet::get`

```text
T get(int v) const;
```

頂点 `v` の現在値を返します。$O(\log^2(n+1))$ 時間です。

[使用例](../Examples/tree_contour_example.cpp) ／ [区間和のVerify](../Verify/current/submissions/vertex_add_range_contour_sum_on_tree.cpp) ／ [区間加算のVerify](../Verify/current/submissions/vertex_get_range_contour_add_on_tree.cpp)

[アルゴリズム解説](algorithms/tree_contour.md)
