# 各頂点を削除した場合の連結成分数

[Vertex_Deletion_Components.cpp](../Graph/Vertex_Deletion_Components.cpp) は、無向グラフから頂点を一つ取り除いたときに、連結成分がいくつ残るかを全頂点について求めます。各回で除くのは、元のグラフの 1 頂点とそれにつながる辺です。

たとえば頂点 $0$、$1$、$2$ を順に結び、頂点 $3$ は孤立させます。元は 2 成分です。頂点 $1$ を除くと $0$ と $2$ が分かれて 3 成分になり、代わりに $3$ を除くと 1 成分が残ります。

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const auto counts = sirkit::vertex_deletion_component_counts(4, edges);
assert(counts.original_count == 2);
assert(counts.after_deleting[1] == 3);
assert(counts.after_deleting[3] == 1);
```

## API

頂点は `0` から `n - 1` までの整数で、各辺は端点の組です。自己ループ、多重辺、孤立頂点も扱えます。どちらの関数も入力を変更せず、結果の配列は戻り値が所有します。

`n` が負なら `std::length_error` を、端点が範囲外なら `std::out_of_range` を投げます。`SKIP_RUNTIME_CHECKS` を定義した場合もこの二つの検査は行います。

### vertex_deletion_component_counts

```text
VertexDeletionComponentCounts vertex_deletion_component_counts(
    int n, std::span<const std::pair<int, int>> edges);
```

連結成分数だけが必要なときに使います。戻り値の `original_count` は削除前の連結成分数です。`after_deleting` は長さ `n` の `std::vector<int>` で、`after_deleting[v]` は頂点 `v` を除いた後のグラフ全体の連結成分数です。

頂点 `v` が関節点かどうかは、`after_deleting[v] > original_count` で判定できます。`original_count` の型は `int` です。

### vertex_deletion_components

```text
VertexDeletionComponentsResult vertex_deletion_components(
    int n, std::span<const std::pair<int, int>> edges);
```

同じ `original_count` と `after_deleting` に加えて、長さ `n` の `separated_pairs` を返します。

`separated_pairs[v]` は、削除前に連結で、`v` を除くと初めて非連結になる頂点対の数です。頂点の順序は区別せず、`v` 自身は対に含めません。`separated_pairs` の型は `std::vector<std::uint64_t>` です。冒頭の例で `1` を除くと分かれるのは `0` と `2` の 1 組です。

```cpp
const std::array edges{std::pair{0, 1}, std::pair{1, 2}};
const auto result = sirkit::vertex_deletion_components(4, edges);
assert(result.after_deleting[1] == 3);
assert(result.separated_pairs[1] == 1);
assert(result.separated_pairs[3] == 0);
```

## 計算量と境界

どちらの関数も頂点数 $n$、辺数 $m$ に対して $O(n+m+1)$ 時間・領域です。`vertex_deletion_component_counts` は頂点対を数える処理とその結果の配列を省きます。頂点数が 0 なら `original_count` は 0 で、結果の配列はすべて空です。

[実行できる使用例](../Examples/vertex_deletion_components_example.cpp) で両方の関数を試せます。[ABC334 G](https://atcoder.jp/contests/abc334/tasks/abc334_g) の [Verify](../Verify/current/submissions/vertex_deletion_components.cpp) では緑色のマスを一つ消した後の成分数を使って期待値を求めます。

[アルゴリズム解説](algorithms/vertex_deletion_components.md)
